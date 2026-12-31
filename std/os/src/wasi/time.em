// Clocks.

#![when(os == "wasi")]

use info::SEC;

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
