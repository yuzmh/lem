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

// Threads.

extern "C" {
    fn pthread_create(
        to: *mut usize,
        how: *const u8,
        run: fn(*mut u8) -> *mut u8,
        with: *mut u8,
    ) -> i32;
    fn pthread_join(id: usize, result: *mut *mut u8) -> i32;
    fn sysconf(what: i32) -> isize;
}

// Runs `run(with)` in a new thread, if there can be one more. `with` has to stay until `join`.
#[unsafe(mem)]
pub fn spawn(run: fn(*mut u8) -> *mut u8, with: *mut u8) -> Option<usize> {
    let mut id = 0usize;
    let none = 0 as usize as *const u8;

    #[unsafe(ffi)]
    if pthread_create(&mut id as *mut usize, none, run, with) != 0 {
        return None;
    }

    Some(id)
}

pub fn join(id: usize) {
    #[unsafe(ffi)]
    pthread_join(id, 0 as usize as *mut *mut u8);
}

// The number by which each system knows how many processors are on.
#[when(os == "linux" && abi != "android" || os == "emscripten" || os == "hurd")]
const PROCESSORS: i32 = 84;
#[when(abi == "android")]
const PROCESSORS: i32 = 97;
#[when(apple || os == "freebsd" || os == "dragonfly")]
const PROCESSORS: i32 = 58;
#[when(os == "openbsd")]
const PROCESSORS: i32 = 503;
#[when(os == "netbsd")]
const PROCESSORS: i32 = 1002;
#[when(os == "solaris")]
const PROCESSORS: i32 = 15;
#[when(os == "haiku")]
const PROCESSORS: i32 = 35;
#[when(os == "aix")]
const PROCESSORS: i32 = 72;

// Files of other systems are checked too, where there is no such number.
#[when(!(os == "windows" || os == "wasi"))]
pub fn processors() -> usize {
    #[unsafe(ffi)]
    sysconf(PROCESSORS).max(1) as usize
}

// `wait` sleeps while `at` is `old`, until `wake`, and may also return without one. Linux, the
// BSDs and Apple have a call for this, and the others get one lock for all.

#[when(os == "linux")]
extern "C" {
    fn syscall(number: isize, ...) -> isize;
}

// `futex` has a number of its own on each processor.
#[when(os == "linux" && arch == "x86_64")]
const FUTEX: isize = if __size::<usize>() == 4 { 0x400000ca } else { 202 };

#[when(os == "linux" && (arch == "x86" || arch == "arm" || arch == "armeb" || arch == "thumb"
    || arch == "thumbeb" || arch == "m68k"))]
const FUTEX: isize = if __size::<usize>() == 4 && arch == "m68k" { 235 } else { 240 };

#[when(os == "linux" && (arch == "aarch64" || arch == "aarch64_be" || arch == "riscv64"
    || arch == "loongarch64" || arch == "loongarch32" || arch == "hexagon"))]
const FUTEX: isize = 98;

#[when(os == "linux" && (arch == "riscv32" || arch == "riscv32be"))]
const FUTEX: isize = 422;

#[when(os == "linux" && (arch == "powerpc" || arch == "powerpcle" || arch == "powerpc64"
    || arch == "powerpc64le"))]
const FUTEX: isize = 221;

#[when(os == "linux" && arch == "s390x")]
const FUTEX: isize = 238;

#[when(os == "linux" && (arch == "mips" || arch == "mipsel"))]
const FUTEX: isize = 4238;

#[when(os == "linux" && (arch == "mips64" || arch == "mips64el"))]
const FUTEX: isize = if __size::<usize>() == 8 { 5194 } else { 6194 };

#[when(os == "linux" && (arch == "sparc" || arch == "sparcel" || arch == "sparc64"))]
const FUTEX: isize = 142;

#[when(os == "linux")]
pub fn wait(at: &Atomic<u32>, old: u32) {
    // 128 is FUTEX_WAIT of this program only, without a time limit.
    #[unsafe(ffi)]
    syscall(FUTEX, at as *const Atomic<u32>, 128i32, old, 0usize);
}

#[when(os == "linux")]
pub fn wake(at: &Atomic<u32>, all: bool) {
    let n = if all { i32::MAX } else { 1 };

    // 129 is FUTEX_WAKE.
    #[unsafe(ffi)]
    syscall(FUTEX, at as *const Atomic<u32>, 129i32, n);
}

#[when(os == "freebsd")]
extern "C" {
    fn _umtx_op(at: *const Atomic<u32>, what: i32, value: usize, size: usize, time: usize) -> i32;
}

// UMTX_OP_WAIT_UINT_PRIVATE is 15, and UMTX_OP_WAKE_PRIVATE is 16.
#[when(os == "freebsd")]
pub fn wait(at: &Atomic<u32>, old: u32) {
    #[unsafe(ffi)]
    _umtx_op(at as *const Atomic<u32>, 15, old as usize, 0, 0);
}

#[when(os == "freebsd")]
pub fn wake(at: &Atomic<u32>, all: bool) {
    #[unsafe(ffi)]
    _umtx_op(at as *const Atomic<u32>, 16, if all { 0x7fffffff } else { 1 }, 0, 0);
}

#[when(os == "dragonfly")]
extern "C" {
    fn umtx_sleep(at: *const Atomic<u32>, old: i32, micros: i32) -> i32;
    fn umtx_wakeup(at: *const Atomic<u32>, n: i32) -> i32;
}

#[when(os == "dragonfly")]
pub fn wait(at: &Atomic<u32>, old: u32) {
    #[unsafe(ffi)]
    umtx_sleep(at as *const Atomic<u32>, old as i32, 0);
}

// 0 wakes all.
#[when(os == "dragonfly")]
pub fn wake(at: &Atomic<u32>, all: bool) {
    #[unsafe(ffi)]
    umtx_wakeup(at as *const Atomic<u32>, if all { 0 } else { 1 });
}

#[when(os == "openbsd")]
extern "C" {
    fn futex(at: *const Atomic<u32>, what: i32, value: i32, time: usize, other: usize) -> i32;
}

// FUTEX_WAIT is 1 and FUTEX_WAKE 2, and 128 is for this program only.
#[when(os == "openbsd")]
pub fn wait(at: &Atomic<u32>, old: u32) {
    #[unsafe(ffi)]
    futex(at as *const Atomic<u32>, 129, old as i32, 0, 0);
}

#[when(os == "openbsd")]
pub fn wake(at: &Atomic<u32>, all: bool) {
    #[unsafe(ffi)]
    futex(at as *const Atomic<u32>, 130, if all { i32::MAX } else { 1 }, 0, 0);
}

// Apple has had these since macOS 10.12: its documented ones only since 14.4.
#[when(apple)]
extern "C" {
    fn __ulock_wait(what: u32, at: *const Atomic<u32>, old: u64, micros: u32) -> i32;
    fn __ulock_wake(what: u32, at: *const Atomic<u32>, value: u64) -> i32;
}

// 1 compares a number of 32 bits, and 0x100 wakes all.
#[when(apple)]
pub fn wait(at: &Atomic<u32>, old: u32) {
    #[unsafe(ffi)]
    __ulock_wait(1, at as *const Atomic<u32>, old as u64, 0);
}

#[when(apple)]
pub fn wake(at: &Atomic<u32>, all: bool) {
    #[unsafe(ffi)]
    __ulock_wake(if all { 0x101 } else { 1 }, at as *const Atomic<u32>, 0);
}

#[when(!(os == "linux" || apple || os == "freebsd" || os == "dragonfly" || os == "openbsd"))]
extern "C" {
    fn pthread_mutex_init(mutex: *mut u8, how: *const u8) -> i32;
    fn pthread_mutex_lock(mutex: *mut u8) -> i32;
    fn pthread_mutex_unlock(mutex: *mut u8) -> i32;
    fn pthread_cond_init(cond: *mut u8, how: *const u8) -> i32;
    fn pthread_cond_wait(cond: *mut u8, mutex: *mut u8) -> i32;
    fn pthread_cond_broadcast(cond: *mut u8) -> i32;
    fn calloc(n: usize, size: usize) -> *mut u8;
    fn free(at: *mut u8);
}

// A mutex, and behind 128 bytes a condition, which are made at the first use. 128 bytes hold
// either of them on these systems.
#[when(!(os == "linux" || apple || os == "freebsd" || os == "dragonfly" || os == "openbsd"))]
fn park() -> (*mut u8, *mut u8) {
    static PARK: Atomic<usize> = Atomic::new(0);

    let mut at = PARK.load(Acquire);

    if at == 0 {
        #[unsafe(ffi)]
        {
            let new = calloc(1, 256);

            assert!(new as usize != 0);
            pthread_mutex_init(new, 0 as usize as *const u8);
            pthread_cond_init(new.at(128), 0 as usize as *const u8);

            // Another thread may have been faster.
            at = PARK.cas(0, new as usize, AcqRel);

            if at == 0 {
                at = new as usize;
            } else {
                free(new);
            }
        }
    }

    (at as *mut u8, (at + 128) as *mut u8)
}

#[when(!(os == "linux" || apple || os == "freebsd" || os == "dragonfly" || os == "openbsd"))]
pub fn wait(at: &Atomic<u32>, old: u32) {
    let (mutex, cond) = park();

    #[unsafe(ffi)]
    {
        pthread_mutex_lock(mutex);

        if at.load(SeqCst) == old {
            pthread_cond_wait(cond, mutex);
        }

        pthread_mutex_unlock(mutex);
    }
}

// All that sleep share one condition, so all of them have to look again.
#[when(!(os == "linux" || apple || os == "freebsd" || os == "dragonfly" || os == "openbsd"))]
pub fn wake(at: &Atomic<u32>, all: bool) {
    let (mutex, cond) = park();

    #[unsafe(ffi)]
    {
        pthread_mutex_lock(mutex);
        pthread_cond_broadcast(cond);
        pthread_mutex_unlock(mutex);
    }
}

// Random numbers.

#[when(!(apple || os == "freebsd" || os == "netbsd" || os == "openbsd" || os == "dragonfly"
    || abi == "android"))]
extern "C" {
    fn getentropy(to: *mut u8, size: usize) -> i32;
}

#[when(apple || os == "freebsd" || os == "netbsd" || os == "openbsd" || os == "dragonfly"
    || abi == "android")]
extern "C" {
    fn arc4random_buf(to: *mut u8, size: usize);
}

// Fills `to` from the generator of the system for secrets.
#[when(!(apple || os == "freebsd" || os == "netbsd" || os == "openbsd" || os == "dragonfly"
    || abi == "android"))]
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

// This one cannot fail.
#[when(apple || os == "freebsd" || os == "netbsd" || os == "openbsd" || os == "dragonfly"
    || abi == "android")]
pub fn random(to: &mut [u8]) -> Result<(), Error> {
    #[unsafe(ffi)]
    arc4random_buf(to as *mut u8, to.len());
    Ok(())
}

// The terminal.

extern "C" {
    fn isatty(file: i32) -> i32;
    fn ioctl(file: i32, what: usize, ...) -> i32;
}

// What asks a terminal for its size. Linux has other numbers than the BSDs, but not on all
// processors.
#[when((os == "linux" || os == "emscripten") && !(arch == "powerpc" || arch == "powerpcle"
    || arch == "powerpc64" || arch == "powerpc64le" || arch == "mips" || arch == "mipsel"
    || arch == "mips64" || arch == "mips64el" || arch == "sparc" || arch == "sparcel"
    || arch == "sparc64"))]
const WINDOW: usize = 0x5413;

#[when(apple || os == "freebsd" || os == "netbsd" || os == "openbsd" || os == "dragonfly"
    || os == "aix" || os == "linux" && (arch == "powerpc" || arch == "powerpcle"
    || arch == "powerpc64" || arch == "powerpc64le" || arch == "mips" || arch == "mipsel"
    || arch == "mips64" || arch == "mips64el" || arch == "sparc" || arch == "sparcel"
    || arch == "sparc64"))]
const WINDOW: usize = 0x40087468;

#[when(os == "solaris")]
const WINDOW: usize = 0x5468;

#[when(os == "haiku")]
const WINDOW: usize = 0x800c;

pub fn tty(file: u32) -> bool {
    #[unsafe(ffi)]
    isatty(file as i32) != 0
}

// The columns and rows of the terminal behind `file`.
#[when(!(os == "windows" || os == "wasi"))]
pub fn size(file: u32) -> Option<(usize, usize)> {
    // Rows, columns, and two sizes in dots.
    let mut all = [0u16; 4];

    #[unsafe(ffi)]
    if ioctl(file as i32, WINDOW, &mut all as *mut u16) != 0 || all[1] == 0 {
        return None;
    }

    Some((all[1] as usize, all[0] as usize))
}

// Whether `file` takes the codes of ANSI, such as for colors.
pub fn ansi(file: u32) -> bool {
    tty(file)
}
