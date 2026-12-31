// Threads.

#![when(os == "wasi")]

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
