// These tests have an allocator of their own, as a program can.

use alloc::{heap, list, Alloc, Box, Bump};

struct Counting {
    inner: heap::System,
    now: atomic<usize>,
}

impl Alloc for Counting {
    fn alloc(&self, size: usize, align: usize) -> *mut u8 {
        self.now.add(size);
        self.inner.alloc(size, align)
    }

    fn resize(&self, at: *mut u8, old: usize, new: usize, align: usize) -> *mut u8 {
        self.now.add(new -% old);
        self.inner.resize(at, old, new, align)
    }

    fn free(&self, at: *mut u8, size: usize, align: usize) {
        self.now.sub(size);
        self.inner.free(at, size, align);
    }
}

#[global]
static COUNTING: Counting = Counting {
    inner: heap::System {},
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

#[align(256)]
struct Wide {
    x: u8,
}

#[test]
fn large_alignments() {
    let mut v = list!(Wide { x: 1 });

    for i in 0..20 {
        v.push(Wide { x: i });
        same!(v.all() as *const Wide as usize % 256, 0);
    }

    same!(v[20].x, 19);
}

static SMALL: Bump<256> = Bump::new();

#[test]
fn bytes_of_a_static() {
    let a = SMALL.alloc(3, 1);
    let b = SMALL.alloc(8, 8);

    same!(b as usize % 8, 0);
    assert!(b as usize >= a as usize + 3);
    SMALL.free(b, 8, 8);
    same!(SMALL.alloc(8, 8) as usize, b as usize);
    assert!(core::ptr::isnull(SMALL.alloc(300, 1)));
}
