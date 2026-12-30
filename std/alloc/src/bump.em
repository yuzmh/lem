// An allocator for programs without a system: `N` bytes in a static, which are given once.
//
//     #[global]
//     static MEMORY: Bump<65536> = Bump::new();

use core::{mem::alignup, ptr};

pub struct Bump<N: usize> {
    used: atomic<usize>,
    all: [u8; N],
}

impl Bump<N> {
    pub const fn new() -> Self {
        Self {
            used: atomic::new(0),
            all: [0; N],
        }
    }

    // How many bytes are left.
    pub fn left(&self) -> usize {
        N - self.used.load(relaxed)
    }
}

impl Alloc for Bump<N> {
    fn alloc(&self, size: usize, align: usize) -> *mut u8 {
        let start = &self.all as *const u8 as usize;
        let mut used = self.used.load(relaxed);

        loop {
            let from = alignup(start + used, align) - start;

            if from > N || size > N - from {
                return ptr::nullmut::<u8>();
            }

            let now = self.used.cas(used, from + size);

            if now == used {
                return (start + from) as *mut u8;
            }

            used = now;
        }
    }

    fn resize(&self, at: *mut u8, old: usize, new: usize, align: usize) -> *mut u8 {
        if new <= old {
            return at;
        }

        heap::moved(self, at, old, new, align)
    }

    // Only the last area can be used again.
    fn free(&self, at: *mut u8, size: usize, align: usize) {
        let from = at as usize - &self.all as *const u8 as usize;

        self.used.cas(from + size, from);
    }
}
