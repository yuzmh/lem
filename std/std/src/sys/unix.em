// Systems like Unix. Where they differ, `when` stands before the number or the name.

use sys::Error;
use time::SEC;

// Errors.

extern "C" {
    #[when(os == "linux" && abi != "android")]
    #[name("__errno_location")]
    pub fn place() -> *const i32;

    #[when(apple || os == "freebsd" || os == "dragonfly")]
    #[name("__error")]
    pub fn place() -> *const i32;

    #[when(!(os == "linux" && abi != "android" || apple || os == "freebsd" || os == "dragonfly"))]
    #[name("__errno")]
    pub fn place() -> *const i32;
}

// Time.

#[repr(c)]
struct Spec {
    secs: isize,
    nanos: isize,
}

extern "C" {
    fn clock_gettime(clock: i32, to: *mut Spec) -> i32;
    fn nanosleep(time: *const Spec, left: *mut Spec) -> i32;
}

// The clock that nobody sets.
#[when(os == "linux" || os == "emscripten")]
const STEADY: i32 = 1;

#[when(apple)]
const STEADY: i32 = 6;

#[when(os == "netbsd" || os == "openbsd")]
const STEADY: i32 = 3;

#[when(!(os == "linux" || os == "emscripten" || apple || os == "netbsd" || os == "openbsd"))]
const STEADY: i32 = 4;

fn clock(which: i32) -> u64 {
    let mut t = Spec { secs: 0, nanos: 0 };

    #[unsafe(ffi)]
    clock_gettime(which, &mut t as *mut Spec);
    t.secs as u64 *% SEC +% t.nanos as u64
}

pub fn now() -> u64 {
    clock(STEADY)
}

pub fn unix() -> u64 {
    clock(0)
}

pub fn sleep(nanos: u64) {
    let mut left = Spec { secs: (nanos / SEC) as isize, nanos: (nanos % SEC) as isize };
    let at = &mut left as *mut Spec;

    // After a signal, `left` has what is left.
    #[unsafe(ffi)]
    while nanosleep(at as *const Spec, at) != 0 && Error::last() == Error::AGAIN {}
}
