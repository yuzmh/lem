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

// `time_t` has 64 bits on these also where addresses have 32: musl, the BSDs but FreeBSD on x86,
// and Linux on RISC-V and LoongArch. musl has other names for its functions there, and NetBSD
// everywhere.
#[when(abi == "musl" || abi == "muslsf" || abi == "muslx32" || abi == "musln32"
    || abi == "gnux32" || arch == "riscv32" || arch == "loongarch32" || os == "emscripten"
    || os == "netbsd" || os == "openbsd" || os == "freebsd" && arch != "x86")]
type Secs = i64;

#[when(!(abi == "musl" || abi == "muslsf" || abi == "muslx32" || abi == "musln32"
    || abi == "gnux32" || arch == "riscv32" || arch == "loongarch32" || os == "emscripten"
    || os == "netbsd" || os == "openbsd" || os == "freebsd" && arch != "x86"))]
type Secs = isize;

// The nanoseconds are a `long`, with 64 bits of glibc on x32. musl has padding before a `long` of
// 32 bits where the highest byte is first, and both together are read as one number.
#[when(abi == "gnux32" || big && (abi == "musl" || abi == "muslsf"))]
type Nanos = i64;

#[when(!(abi == "gnux32" || big && (abi == "musl" || abi == "muslsf")))]
type Nanos = isize;

#[repr(c)]
struct Spec {
    secs: Secs,
    nanos: Nanos,
}

extern "C" {
    #[when(!(os == "netbsd" || (abi == "musl" || abi == "muslsf") && word == "32"
        && arch != "riscv32" && arch != "loongarch32"))]
    fn clock_gettime(clock: i32, to: *mut Spec) -> i32;

    #[when(!(os == "netbsd" || (abi == "musl" || abi == "muslsf") && word == "32"
        && arch != "riscv32" && arch != "loongarch32"))]
    fn nanosleep(time: *const Spec, left: *mut Spec) -> i32;

    #[when((abi == "musl" || abi == "muslsf") && word == "32" && arch != "riscv32"
        && arch != "loongarch32")]
    #[name("__clock_gettime64")]
    fn clock_gettime(clock: i32, to: *mut Spec) -> i32;

    #[when((abi == "musl" || abi == "muslsf") && word == "32" && arch != "riscv32"
        && arch != "loongarch32")]
    #[name("__nanosleep_time64")]
    fn nanosleep(time: *const Spec, left: *mut Spec) -> i32;

    #[when(os == "netbsd")]
    #[name("__clock_gettime50")]
    fn clock_gettime(clock: i32, to: *mut Spec) -> i32;

    #[when(os == "netbsd")]
    #[name("__nanosleep50")]
    fn nanosleep(time: *const Spec, left: *mut Spec) -> i32;
}

// The clock that nobody sets, and that of the time since 1970.
#[when(os == "linux" || os == "emscripten" || os == "fuchsia" || os == "hurd")]
const CLOCKS: (i32, i32) = (1, 0);

#[when(apple)]
const CLOCKS: (i32, i32) = (6, 0);

#[when(os == "netbsd" || os == "openbsd")]
const CLOCKS: (i32, i32) = (3, 0);

#[when(os == "haiku")]
const CLOCKS: (i32, i32) = (0, -1);

#[when(os == "aix")]
const CLOCKS: (i32, i32) = (10, 9);

#[when(!(os == "linux" || os == "emscripten" || os == "fuchsia" || os == "hurd" || apple
    || os == "netbsd" || os == "openbsd" || os == "haiku" || os == "aix"))]
const CLOCKS: (i32, i32) = (4, 0);

fn clock(which: i32) -> u64 {
    let mut t = Spec { secs: 0, nanos: 0 };

    #[unsafe(ffi)]
    clock_gettime(which, &mut t as *mut Spec);
    t.secs as u64 *% SEC +% t.nanos as u64
}

pub fn now() -> u64 {
    clock(CLOCKS.0)
}

pub fn unix() -> u64 {
    clock(CLOCKS.1)
}

pub fn sleep(nanos: u64) {
    // More seconds than a `time_t` of 32 bits has would be for ever anyway.
    let secs = (nanos / SEC).min(Secs::MAX as u64) as Secs;
    let mut left = Spec { secs, nanos: (nanos % SEC) as Nanos };
    let at = &mut left as *mut Spec;

    // After a signal, `left` has what is left.
    #[unsafe(ffi)]
    while nanosleep(at as *const Spec, at) != 0 && Error::last() == Error::AGAIN {}
}

