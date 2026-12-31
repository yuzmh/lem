// WebAssembly with the interface for systems, whose library for C is much like that of Unix.

use sys::Error;
use time::SEC;

extern "C" {
    #[name("__errno_location")]
    pub fn place() -> *const i32;
}

// Time.

#[repr(c)]
struct Spec {
    secs: i64,
    nanos: isize,
}

extern "C" {
    static _CLOCK_MONOTONIC: u8;
    static _CLOCK_REALTIME: u8;

    fn clock_gettime(clock: *const u8, to: *mut Spec) -> i32;
    fn nanosleep(time: *const Spec, left: *mut Spec) -> i32;
}

fn clock(which: *const u8) -> u64 {
    let mut t = Spec { secs: 0, nanos: 0 };

    #[unsafe(ffi)]
    clock_gettime(which, &mut t as *mut Spec);
    t.secs as u64 *% SEC +% t.nanos as u64
}

pub fn now() -> u64 {
    #[unsafe(ffi)]
    clock(&_CLOCK_MONOTONIC as *const u8)
}

pub fn unix() -> u64 {
    #[unsafe(ffi)]
    clock(&_CLOCK_REALTIME as *const u8)
}

pub fn sleep(nanos: u64) {
    let mut left = Spec { secs: (nanos / SEC) as i64, nanos: (nanos % SEC) as isize };
    let at = &mut left as *mut Spec;

    #[unsafe(ffi)]
    nanosleep(at as *const Spec, at);
}

// Threads.

// There are none, so the work runs one after another.
#[unsafe(mem)]
pub fn spawn(run: fn(*mut u8) -> *mut u8, with: *mut u8) -> Option<usize> {
    None
}

pub fn join(id: usize) {}

pub fn processors() -> usize {
    1
}

// Nobody could ever wake: what waits here would wait for ever.
pub fn wait(at: &Atomic<u32>, old: u32) {
    panic!("this waits for another thread, and there is none");
}

pub fn wake(at: &Atomic<u32>, all: bool) {}

// The network.

// The interface for systems has no sockets to open, so there is no function for the network
// here, and a program that uses `std::net` is refused.
pub type Socket = i32;

pub const LATE: i32 = 6;

// Random numbers.

extern "C" {
    fn getentropy(to: *mut u8, size: usize) -> i32;
}

pub fn random(to: &mut [u8]) -> Result<(), Error> {
    let mut from = 0usize;

    // The system gives up to 256 bytes at once.
    while from < to.len() {
        let end = (from + 256).min(to.len());
        let part = &mut to[from..end];

        #[unsafe(ffi)]
        if getentropy(part as *mut u8, part.len()) != 0 {
            return Err(Error::last());
        }

        from = end;
    }

    Ok(())
}

// The terminal.

extern "C" {
    fn isatty(file: i32) -> i32;
}

pub fn tty(file: u32) -> bool {
    #[unsafe(ffi)]
    isatty(file as i32) != 0
}

// The system does not tell.
pub fn size(file: u32) -> Option<(usize, usize)> {
    None
}

pub fn ansi(file: u32) -> bool {
    tty(file)
}
