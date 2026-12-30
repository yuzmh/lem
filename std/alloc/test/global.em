// These tests have an allocator of their own, as a program can.

use alloc::{heap, list, Alloc, Box, Libc, String, Vec};

struct Counting {
    inner: Libc,
    now: atomic<usize>,
}

impl Alloc for Counting {
    fn alloc(&self, size: usize, align: usize) -> *mut u8 {
        self.now.add(size);
        self.inner.alloc(size, align)
    }

    // By a new area and a copy, which moves all that grows.
    fn resize(&self, at: *mut u8, old: usize, new: usize, align: usize) -> *mut u8 {
        heap::moved(self, at, old, new, align)
    }

    fn free(&self, at: *mut u8, size: usize, align: usize) {
        self.now.sub(size);
        self.inner.free(at, size, align);
    }
}

#[global]
static COUNTING: Counting = Counting {
    inner: Libc {},
    now: atomic::new(0),
};

#[test]
fn the_program_gives_the_memory() {
    {
        let b = Box::new(1u64);
        let v = list!(1u8, 2, 3, 4, 5);

        same!(COUNTING.now.load(), 13);
    }

    same!(COUNTING.now.load(), 0);
}

#[test]
fn growing() {
    {
        let mut v = Vec::<u32>::new();
        let mut s = String::new();

        for i in 0..100 {
            v.push(i);
            s += "x";
        }

        assert!(v[99] == 99 && s.len() == 100);
    }

    same!(COUNTING.now.load(), 0);
}

#[align(256)]
struct Wide {
    x: u8,
}

#[test]
fn large_alignments() {
    {
        let mut v = list!(Wide { x: 1 });

        for i in 0..20 {
            v.push(Wide { x: i });
            same!(&v[0] as *const Wide as usize % 256, 0);
        }

        same!(v[20].x, 19);
    }

    same!(COUNTING.now.load(), 0);
}
