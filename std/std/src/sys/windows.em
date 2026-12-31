// Windows, by its library for C, and by its own functions where that has none.

use sys::Error;

// Errors.

extern "C" {
    #[name("_errno")]
    pub fn place() -> *const i32;
}

// Time.

extern "C" {
    fn QueryPerformanceCounter(to: *mut i64) -> i32;
    fn QueryPerformanceFrequency(to: *mut i64) -> i32;
    fn GetSystemTimePreciseAsFileTime(to: *mut u64);
    fn Sleep(millis: u32);
}

pub fn now() -> u64 {
    let (mut ticks, mut each) = (0i64, 1i64);

    #[unsafe(ffi)]
    {
        QueryPerformanceCounter(&mut ticks as *mut i64);
        QueryPerformanceFrequency(&mut each as *mut i64);
    }

    (ticks as u128 * 1000000000 / each.max(1) as u128) as u64
}

pub fn unix() -> u64 {
    let mut t = 0u64;

    #[unsafe(ffi)]
    GetSystemTimePreciseAsFileTime(&mut t as *mut u64);

    // It counts parts of 100 nanoseconds since the year 1601.
    (t -% 116444736000000000) *% 100
}

pub fn sleep(nanos: u64) {
    let mut left = nanos.div_up(1000000);

    while left > 0 {
        let part = left.min(1000000000);

        #[unsafe(ffi)]
        Sleep(part as u32);
        left -= part;
    }
}

// Threads.

extern "C" {
    fn _beginthreadex(
        security: usize,
        stack: u32,
        run: fn(*mut u8) -> *mut u8,
        with: *mut u8,
        how: u32,
        id: usize,
    ) -> usize;
    fn WaitForSingleObject(handle: usize, millis: u32) -> u32;
    fn CloseHandle(handle: usize) -> i32;
    fn GetActiveProcessorCount(group: u16) -> u32;
    fn AcquireSRWLockExclusive(lock: *mut usize);
    fn ReleaseSRWLockExclusive(lock: *mut usize);
    fn SleepConditionVariableSRW(cond: *mut usize, lock: *mut usize, millis: u32, how: u32) -> i32;
    fn WakeAllConditionVariable(cond: *mut usize);
}

// Runs `run(with)` in a new thread, if there can be one more. `with` has to stay until `join`.
#[unsafe(mem)]
pub fn spawn(run: fn(*mut u8) -> *mut u8, with: *mut u8) -> Option<usize> {
    let handle = #[unsafe(ffi)]
    _beginthreadex(0, 0, run, with, 0, 0);

    if handle == 0 { None } else { Some(handle) }
}

pub fn join(handle: usize) {
    #[unsafe(ffi)]
    {
        WaitForSingleObject(handle, u32::MAX);
        CloseHandle(handle);
    }
}

pub fn processors() -> usize {
    // 0xffff is all groups of processors.
    #[unsafe(ffi)]
    GetActiveProcessorCount(0xffff).max(1) as usize
}

// The locks and conditions of Windows are a pointer that is 0 at first. An address shares one of
// each with some others, so all that sleep on them have to look again.
static mut PARKS: [[usize; 2]; 16] = [[0; 2]; 16];

fn park(at: &Atomic<u32>) -> (*mut usize, *mut usize) {
    let i = (at as *const Atomic<u32> as usize >> 2) % 16;

    #[unsafe(mem)]
    {
        let both = &mut PARKS[i] as *mut [usize; 2] as *mut usize;

        (both, both.at(1))
    }
}

// Sleeps while `at` is `old`, until `wake`, and may also return without one.
pub fn wait(at: &Atomic<u32>, old: u32) {
    let (lock, cond) = park(at);

    #[unsafe(ffi)]
    {
        AcquireSRWLockExclusive(lock);

        if at.load(SeqCst) == old {
            SleepConditionVariableSRW(cond, lock, u32::MAX, 0);
        }

        ReleaseSRWLockExclusive(lock);
    }
}

pub fn wake(at: &Atomic<u32>, all: bool) {
    let (lock, cond) = park(at);

    #[unsafe(ffi)]
    {
        // Who has looked at `at` before it changed is asleep once the lock is free.
        AcquireSRWLockExclusive(lock);
        ReleaseSRWLockExclusive(lock);
        WakeAllConditionVariable(cond);
    }
}

// Random numbers.

extern "C" {
    // `RtlGenRandom`, by the name that the library exports.
    #[name("SystemFunction036")]
    fn generate(to: *mut u8, size: u32) -> u8;
}

pub fn random(to: &mut [u8]) -> Result<(), Error> {
    let mut from = 0usize;

    while from < to.len() {
        let end = from + (to.len() - from).min(1 << 30);
        let part = &mut to[from..end];

        #[unsafe(ffi)]
        if generate(part as *mut u8, part.len() as u32) == 0 {
            return Err(Error::last());
        }

        from = end;
    }

    Ok(())
}

// The terminal.

extern "C" {
    fn GetStdHandle(which: u32) -> usize;
    fn GetConsoleMode(file: usize, mode: *mut u32) -> i32;
    fn SetConsoleMode(file: usize, mode: u32) -> i32;
    fn GetConsoleScreenBufferInfo(file: usize, to: *mut i16) -> i32;
}

// The console of the input, the output or that for errors, and how it is set.
fn console(file: u32) -> Option<(usize, u32)> {
    if file > 2 {
        return None;
    }

    let mut mode = 0u32;

    #[unsafe(ffi)]
    {
        // The three are -10, -11 and -12.
        let handle = GetStdHandle(0xfffffff6 - file);

        if GetConsoleMode(handle, &mut mode as *mut u32) == 0 {
            return None;
        }

        Some((handle, mode))
    }
}

pub fn tty(file: u32) -> bool {
    console(file).some()
}

// The columns and rows of the window of the console behind `file`.
pub fn size(file: u32) -> Option<(usize, usize)> {
    let (handle, _) = console(file)?;
    // The size of what is kept, the cursor, the colors, the edges of the window from the left,
    // the top, the right and the bottom, and the largest size.
    let mut all = [0i16; 11];

    #[unsafe(ffi)]
    if GetConsoleScreenBufferInfo(handle, &mut all as *mut i16) == 0 {
        return None;
    }

    Some(((all[7] - all[5] + 1) as usize, (all[8] - all[6] + 1) as usize))
}

// Whether `file` takes the codes of ANSI, which a console of Windows only does once asked to.
pub fn ansi(file: u32) -> bool {
    match console(file) {
        // 1 is processed output, and 4 the codes of a virtual terminal.
        Some((handle, mode)) => #[unsafe(ffi)] SetConsoleMode(handle, mode | 5) != 0,
        None => false,
    }
}
