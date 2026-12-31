// What threads share: locks, values made once, channels and barriers. Who waits sleeps.

use alloc::{Box, Deque};
use os::thread as native;

// Takes `state`, which is 0 while free, 1 while taken, and 2 while others also wait for it.
fn take(state: &Atomic<u32>) {
    if state.cas(0, 1, Acquire) == 0 {
        return;
    }

    while state.swap(2, Acquire) != 0 {
        native::wait(state, 2);
    }
}

fn release(state: &Atomic<u32>) {
    if state.swap(0, Release) == 2 {
        native::wake(state, false);
    }
}

// A value that one thread at a time can have. The value is on the heap, so that a `&Lock` says
// nothing about it.
pub struct Lock<T> {
    state: Atomic<u32>,
    at: *mut T,
}

// Threads that share it only get the value one after another, so it is enough that they can
// have it.
#[unsafe(mem)]
impl Send for Lock<T> {}

impl Lock<T> {
    pub fn new(value: T) -> Self {
        Self { state: Atomic::new(0), at: Box::new(value).leak() }
    }

    // Waits for its turn. The value can be used until the guard ends. A thread that asks again
    // while it has one waits for ever.
    pub fn lock(&self) -> Guard<T> {
        take(&self.state);
        Guard { lock: self, at: self.at }
    }

    // The same, but `None` if somebody else has it.
    pub fn try_lock(&self) -> Option<Guard<T>> {
        if self.state.cas(0, 1, Acquire) != 0 {
            return None;
        }

        Some(Guard { lock: self, at: self.at })
    }
}

impl Drop for Lock<T> {
    fn drop(&mut self) {
        #[unsafe(mem)]
        Box::own(self.at);
    }
}

// The turn of one thread with the value of a `Lock`, which it gives back when it ends. Its
// pointer keeps it in the thread that took the lock.
pub struct Guard<T> {
    lock: &Lock<T>,
    at: *mut T,
}

impl Deref for Guard<T> {
    fn deref(&self) -> &T {
        #[unsafe(mem)]
        &*self.at
    }
}

impl DerefMut for Guard<T> {
    fn deref_mut(&mut self) -> &mut T {
        #[unsafe(mem)]
        &mut *self.at
    }
}

impl Drop for Guard<T> {
    fn drop(&mut self) {
        release(&self.lock.state);
    }
}

// A value that is made when it is first asked for, and then stays. It can be a `static`, and is
// meant for one: it never ends what it holds.
pub struct Once<T> {
    state: Atomic<u32>,
    ready: Atomic<bool>,
    // The value on the heap, which is there once `ready` is.
    at: *const T,
}

#[unsafe(mem)]
impl Send for Once<T> {}

impl Once<T> {
    pub const fn new() -> Self {
        Self { state: Atomic::new(0), ready: Atomic::new(false), at: 0 as usize as *const T }
    }

    // The value, which `make` gives to the first one who asks. `make` cannot ask for it itself.
    pub fn get<F: fn() -> T>(&self, make: F) -> &T {
        if !self.ready.load(Acquire) {
            take(&self.state);

            if !self.ready.load(Relaxed) {
                let new = Box::new(make()).leak() as *const T;

                // Nobody else reads `at` before `ready`. Writing it through a pointer tells the
                // compiler that `self` now keeps what `make` gave.
                #[unsafe(mem)]
                {
                    *(&self.at as *const *const T as *mut *const T) = new;
                }

                self.ready.store(true, Release);
            }

            release(&self.state);
        }

        #[unsafe(mem)]
        &*self.at
    }
}

// What a `Channel` has behind its lock.
struct Line<T> {
    all: Deque<T>,
    closed: bool,
    // How many sleep until more comes, or until there is room.
    waiting: usize,
    full: usize,
}

// Values from any thread to any other, in the order in which they were sent. It grows as far as
// there is memory, so that sending never waits, and two threads cannot wait for each other.
pub struct Channel<T> {
    line: Lock<Line<T>>,
    // Changes with each value and at the end, for who sleeps.
    news: Atomic<u32>,
    // Changes when room is made, for senders that sleep.
    room: Atomic<u32>,
    // How many values fit.
    most: usize,
}

#[unsafe(mem)]
impl Send for Channel<T> {}

impl Channel<T> {
    // A channel that takes as many values as there is memory for, so that sending never waits.
    pub fn new() -> Self {
        Self::bounded(usize::MAX)
    }

    // A channel that holds `most` values: `send` waits while it is full.
    #[pre(most > 0)]
    pub fn bounded(most: usize) -> Self {
        Self {
            line: Lock::new(Line { all: Deque::new(), closed: false, waiting: 0, full: 0 }),
            news: Atomic::new(0),
            room: Atomic::new(0),
            most,
        }
    }

    // Adds `value` at the end. A closed channel takes nothing: then this is `false`, and the value
    // ends.
    pub fn send(&self, value: T) -> bool {
        let waiting = loop {
            let seen;

            {
                let mut line = self.line.lock();

                if line.closed {
                    return false;
                }

                if line.all.len() < self.most {
                    line.all.push(value);
                    self.news.add(1, Relaxed);
                    break line.waiting;
                }

                line.full += 1;
                seen = self.room.load(Relaxed);
            }

            native::wait(&self.room, seen);
            self.line.lock().full -= 1;
        };

        if waiting > 0 {
            native::wake(&self.news, false);
        }

        true
    }

    // The oldest value, if there is one now.
    pub fn try_recv(&self) -> Option<T> {
        let value;
        let full;

        {
            let mut line = self.line.lock();

            value = line.all.pop_front();
            full = line.full;
        }

        if value.some() && full > 0 {
            self.freed();
        }

        value
    }

    // Wakes one sender that sleeps, as there is room now.
    fn freed(&self) {
        self.room.add(1, Relaxed);
        native::wake(&self.room, false);
    }

    // The oldest value, which it waits for. `None` once the channel is closed and empty.
    pub fn recv(&self) -> Option<T> {
        loop {
            let seen;

            match self.try_recv() {
                Some(value) => return Some(value),
                None => {},
            }

            {
                let mut line = self.line.lock();

                if !line.all.empty() {
                    continue;
                }

                if line.closed {
                    return None;
                }

                line.waiting += 1;
                seen = self.news.load(Relaxed);
            }

            native::wait(&self.news, seen);
            self.line.lock().waiting -= 1;
        }
    }

    // No more comes: `recv` gives what is there, and then `None`.
    pub fn close(&self) {
        self.line.lock().closed = true;
        self.news.add(1, Relaxed);
        self.room.add(1, Relaxed);
        native::wake(&self.news, true);
        native::wake(&self.room, true);
    }
}

// A value that many threads can read at once, or one can change. Who wants to change it comes
// before those that ask to read later.
pub struct RwLock<T> {
    // Held by who changes, and passed by each reader on its way in.
    gate: Lock<()>,
    readers: Atomic<u32>,
    at: *mut T,
}

// Threads get the value to read at once and to change one after another.
#[unsafe(mem)]
impl Send for RwLock<T> {}

impl RwLock<T> {
    pub fn new(value: T) -> Self {
        Self { gate: Lock::new(()), readers: Atomic::new(0), at: Box::new(value).leak() }
    }

    // Waits until nobody changes it. A thread that reads and asks to change it waits for ever.
    pub fn read(&self) -> Reading<T> {
        let gate = self.gate.lock();

        self.readers.add(1, Acquire);
        Reading { lock: self, at: self.at }
    }

    // Waits until nobody else has it.
    pub fn write(&self) -> Writing<T> {
        let gate = self.gate.lock();

        loop {
            let n = self.readers.load(Acquire);

            if n == 0 {
                return Writing { gate, at: self.at };
            }

            native::wait(&self.readers, n);
        }
    }
}

impl Drop for RwLock<T> {
    fn drop(&mut self) {
        #[unsafe(mem)]
        Box::own(self.at);
    }
}

// The turn of one of several readers of a `RwLock`.
pub struct Reading<T> {
    lock: &RwLock<T>,
    at: *mut T,
}

impl Deref for Reading<T> {
    fn deref(&self) -> &T {
        #[unsafe(mem)]
        &*self.at
    }
}

impl Drop for Reading<T> {
    fn drop(&mut self) {
        if self.lock.readers.sub(1, Release) == 1 {
            native::wake(&self.lock.readers, false);
        }
    }
}

// The turn of the one that changes the value of a `RwLock`.
pub struct Writing<T> {
    gate: Guard<()>,
    at: *mut T,
}

impl Deref for Writing<T> {
    fn deref(&self) -> &T {
        #[unsafe(mem)]
        &*self.at
    }
}

impl DerefMut for Writing<T> {
    fn deref_mut(&mut self) -> &mut T {
        #[unsafe(mem)]
        &mut *self.at
    }
}

// A meeting point: each of `n` threads that calls `wait` sleeps until all have.
pub struct Barrier {
    line: Lock<(usize, u32)>,
    round: Atomic<u32>,
    n: usize,
}

#[unsafe(mem)]
impl Send for Barrier {}

impl Barrier {
    #[pre(n > 0)]
    pub fn new(n: usize) -> Self {
        Self { line: Lock::new((0, 0)), round: Atomic::new(0), n }
    }

    // `true` for one of the `n`, the last to come. It can be used again after that. All `n` have to
    // run at the same time, so not by `thread::each` where there are no threads.
    pub fn wait(&self) -> bool {
        let round;
        let last;

        {
            let mut line = self.line.lock();

            round = line.1;
            line.0 += 1;
            last = line.0 == self.n;

            if last {
                *line = (0, round +% 1);
                self.round.store(round +% 1, Release);
            }
        }

        if last {
            native::wake(&self.round, true);
        }

        while !last && self.round.load(Acquire) == round {
            native::wait(&self.round, round);
        }

        last
    }
}
