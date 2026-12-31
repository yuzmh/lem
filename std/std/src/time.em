// Clocks. All times are nanoseconds, and `MS` and `SEC` say how many a longer one has.

pub const US: u64 = 1000;
pub const MS: u64 = 1000000;
pub const SEC: u64 = 1000000000;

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
#[when(os == "linux")]
const STEADY: i32 = 1;

#[when(apple)]
const STEADY: i32 = 6;

#[when(os == "netbsd" || os == "openbsd")]
const STEADY: i32 = 3;

#[when(!(os == "linux" || apple || os == "netbsd" || os == "openbsd"))]
const STEADY: i32 = 4;

fn clock(which: i32) -> u64 {
    let mut t = Spec { secs: 0, nanos: 0 };

    #[unsafe(ffi)]
    clock_gettime(which, &mut t as *mut Spec);

    t.secs as u64 *% SEC +% t.nanos as u64
}

// The nanoseconds since some moment, to measure how long something takes.
pub fn now() -> u64 {
    clock(STEADY)
}

// The nanoseconds since the first of January 1970, in Greenwich.
pub fn unix() -> u64 {
    clock(0)
}

// Does nothing for so many nanoseconds.
pub fn sleep(nanos: u64) {
    let mut left = Spec { secs: (nanos / SEC) as isize, nanos: (nanos % SEC) as isize };
    let at = &mut left as *mut Spec;

    // After a signal, `left` has what is left.
    #[unsafe(ffi)]
    while nanosleep(at as *const Spec, at) != 0 && sys::Error::last() == sys::Error::AGAIN {}
}
