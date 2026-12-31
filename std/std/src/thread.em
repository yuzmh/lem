// Work on several processors at once. `both` and `each` wait for all that they began, so a thread
// can borrow what is around it, and none can stay behind. What threads share is in `sync`.

use alloc::Vec;
use os::thread as native;

// How many threads can work at the same time.
pub use os::thread::processors as count;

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
            native::join(id);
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
        work.id = native::spawn(run::<T, F>, work as *mut Work<T, F> as *mut u8);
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
