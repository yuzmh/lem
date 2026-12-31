// Work on several processors at once. `both` and `each` wait for all that they began, so a thread
// can borrow what is around it, and none can stay behind.

use alloc::{Box, Deque, Vec};
use core::ptr;
use sys::host::thread as host;

// A function, the thread that runs it, and what it gave.
struct Work<T, F> {
    f: F,
    id: Option<usize>,
    out: Option<T>,
}

impl Work<T, F> {
    // Waits for the thread, if there is one.
    fn wait(&self) {
        if let Some(id) = self.id {
            host::join(id);
        }
    }
}

// What a new thread does.
fn run<T, F: fn() -> T>(at: *mut u8) -> *mut u8 {
    let work = at as *mut Work<T, F>;

    #[unsafe(mem)]
    (*work).out = Some(((*work).f)());
    at
}

// Runs `work` in a new thread, if there can be one more. It must stay where it is until `wait`.
#[unsafe(mem)]
fn begin<T, F: fn() -> T>(work: &mut Work<T, F>) {
    #[unsafe(mem)]
    {
        work.id = host::spawn(run::<T, F>, work as *mut Work<T, F> as *mut u8);
    }
}

// Runs `f` in a new thread and `g` in this one, and returns what both gave.
pub fn both<A: Send, B, F: fn() -> A + Send, G: fn() -> B>(f: F, g: G) -> (A, B) {
    let mut work = Work { f, id: None, out: None };

    #[unsafe(mem)]
    begin(&mut work);

    let b = g();

    work.wait();

    // That `f` can also run here tells the compiler what the result borrows.
    let a = match work.out {
        Some(a) => a,
        None => (work.f)(),
    };

    (a, b)
}

// Runs `f(0)`, `f(1)` and so on up to `f(n - 1)`, each in a thread of its own, and returns what
// they gave in this order.
pub fn each<T: Send, F: fn(usize) -> T + Send>(n: usize, f: F) -> Vec<T> {
    // All threads end before `f` does.
    let at = &f as *const F as usize;
    let mut all = Vec::from((0..n).map(|i| Work {
        f: || #[unsafe(mem)] (*(at as *const F))(i),
        id: None,
        out: None::<T>,
    }));
    let mut out = Vec::with(n);

    for work in &mut all {
        #[unsafe(mem)]
        begin(work);
    }

    for work in &all {
        work.wait();
    }

    for (i, work) in all.each().index() {
        // As in `both`.
        out.push(match work.out {
            Some(x) => x,
            None => f(i),
        });
    }

    out
}

// How many threads can work at the same time.
pub fn count() -> usize {
    host::processors()
}

// Takes `state`, which is 0 while free, 1 while taken, and 2 while others also wait for it.
fn take(state: &Atomic<u32>) {
    if state.cas(0, 1, Acquire) == 0 {
        return;
    }

    while state.swap(2, Acquire) != 0 {
        host::wait(state, 2);
    }
}

fn release(state: &Atomic<u32>) {
    if state.swap(0, Release) == 2 {
        host::wake(state, false);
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
    // How many sleep until more comes.
    waiting: usize,
}

// Values from any thread to any other, in the order in which they were sent. It grows as far as
// there is memory, so that sending never waits, and two threads cannot wait for each other.
pub struct Channel<T> {
    line: Lock<Line<T>>,
    // Changes with each value and at the end, for who sleeps.
    news: Atomic<u32>,
}

#[unsafe(mem)]
impl Send for Channel<T> {}

impl Channel<T> {
    pub fn new() -> Self {
        Self {
            line: Lock::new(Line { all: Deque::new(), closed: false, waiting: 0 }),
            news: Atomic::new(0),
        }
    }

    // Adds `value` at the end. A closed channel takes nothing: then this is `false`, and the value
    // ends.
    pub fn send(&self, value: T) -> bool {
        let waiting;

        {
            let mut line = self.line.lock();

            if line.closed {
                return false;
            }

            line.all.push(value);
            waiting = line.waiting;
            self.news.add(1, Relaxed);
        }

        if waiting > 0 {
            host::wake(&self.news, false);
        }

        true
    }

    // The oldest value, which it waits for. `None` once the channel is closed and empty.
    pub fn recv(&self) -> Option<T> {
        loop {
            let seen;

            {
                let mut line = self.line.lock();

                if let Some(value) = line.all.pop_front() {
                    return Some(value);
                }

                if line.closed {
                    return None;
                }

                line.waiting += 1;
                seen = self.news.load(Relaxed);
            }

            host::wait(&self.news, seen);
            self.line.lock().waiting -= 1;
        }
    }

    // No more comes: `recv` gives what is there, and then `None`.
    pub fn close(&self) {
        self.line.lock().closed = true;
        self.news.add(1, Relaxed);
        host::wake(&self.news, true);
    }
}
