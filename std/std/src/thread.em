// Work on several processors at once. Each function here waits for all that it began, so a thread
// can borrow what is around it, and none can stay behind.

use alloc::Vec;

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
            #[unsafe(ffi)]
            pthread_join(id, 0 as usize as *mut *mut u8);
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
    let mut id = 0usize;
    let at = work as *mut Work<T, F> as *mut u8;
    let none = 0 as usize as *const u8;

    #[unsafe(ffi)]
    if pthread_create(&mut id as *mut usize, none, run::<T, F>, at) == 0 {
        work.id = Some(id);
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

// The number by which each system knows how many processors are on.
#[when(os == "linux" && abi != "android")]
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

// How many threads can work at the same time.
pub fn count() -> usize {
    #[unsafe(ffi)]
    sysconf(PROCESSORS).max(1) as usize
}
