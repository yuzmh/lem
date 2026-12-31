// An allocator over `N` bytes of a static, for targets without a library for C. A program can
// have one of another size:
//
//     #[global]
//     static MEMORY: Heap<4096> = Heap::new();
//
// Each block has a size that is a power of two, from 16 bytes on, with a list of the free ones
// for each size. A large free block is halved until it fits. Free blocks are not joined again.

use core::{mem::align_up, ptr};
use heap::moved;

// The number of sizes, one for each bit of an address.
const SIZES: usize = 8 * __size::<usize>();

// The largest block.
const MOST: usize = usize::max_value() / 4 + 1;

// What blocks are aligned to at most.
const PAGE: usize = 4096;

pub struct Heap<N: usize> {
    lock: Atomic<u8>,
    // How many bytes of the region blocks have been made of.
    used: usize,
    // The first free block of each size, or 0. A free block begins with the next one.
    lists: [usize; SIZES],
    region: [u8; N],
}

// The size of the block for `size` bytes with `align`, as a power of two.
#[pre(size <= MOST && align <= PAGE)]
const fn class(size: usize, align: usize) -> usize {
    let n = size.max(align).max(16);

    usize::max_value().count_ones() as usize - (n - 1).leading_zeros() as usize
}

impl Heap<N> {
    pub const fn new() -> Self {
        Self {
            lock: Atomic::new(0),
            used: 0,
            lists: [0; SIZES],
            region: [0; N],
        }
    }

    // How many bytes no block has been made of yet.
    pub fn left(&self) -> usize {
        N - self.used
    }

    #[when(!(arch == "thumb" && !has(v8m) || arch == "avr" || arch == "msp430"))]
    fn lock(&self) {
        while self.lock.cas(0, 1, SeqCst) != 0 {}
    }

    #[when(!(arch == "thumb" && !has(v8m) || arch == "avr" || arch == "msp430"))]
    fn unlock(&self) {
        self.lock.store(0, SeqCst);
    }

    // These processors have no compare and swap, and one core: an interrupt must not ask for
    // memory there.
    #[when(arch == "thumb" && !has(v8m) || arch == "avr" || arch == "msp430")]
    fn lock(&self) {}

    #[when(arch == "thumb" && !has(v8m) || arch == "avr" || arch == "msp430")]
    fn unlock(&self) {}

    // Where the list of the size `2^k` begins. The lock is taken.
    fn list(&self, k: usize) -> *mut usize {
        (&self.lists as *const usize as *mut usize).at(k)
    }

    // Puts the free block at `at` into the list of its size.
    fn push(&self, at: usize, k: usize) {
        #[unsafe(mem)]
        {
            *(at as *mut usize) = *self.list(k);
            *self.list(k) = at;
        }
    }

    // A block of the size `2^k` from the lists, halving a larger one if needed, or 0.
    fn reuse(&self, k: usize) -> usize {
        for found in k..SIZES {
            #[unsafe(mem)]
            {
                let at = *self.list(found);

                if at == 0 {
                    continue;
                }

                *self.list(found) = *(at as *mut usize);

                // The upper halves go back.
                for half in k..found {
                    self.push(at + (1 << half), half);
                }

                return at;
            }
        }

        0
    }

    // A new block of the size `2^k` from the region, or 0.
    fn carve(&self, k: usize) -> usize {
        let size = 1usize << k;
        let base = &self.region as *const u8 as usize;
        let end = base + N;
        let mut from = align_up(base + self.used, 16);
        let at = align_up(from, size.min(PAGE));

        if at > end || size > end - at {
            return 0;
        }

        // What is skipped for the alignment becomes free blocks.
        while from < at {
            let fits = (at - from).ilog2() as usize;
            let aligned = from.trailing_zeros() as usize;
            let part = if aligned >= 12 { fits } else { fits.min(aligned) };

            self.push(from, part);
            from += 1 << part;
        }

        #[unsafe(mem)]
        {
            *(&self.used as *const usize as *mut usize) = at + size - base;
        }

        at
    }
}

impl Alloc for Heap<N> {
    fn alloc(&self, size: usize, align: usize) -> *mut u8 {
        if size > N || size > MOST || align > PAGE {
            return ptr::null_mut::<u8>();
        }

        let k = class(size, align);

        self.lock();

        let mut at = self.reuse(k);

        if at == 0 {
            at = self.carve(k);
        }

        self.unlock();
        at as *mut u8
    }

    fn free(&self, at: *mut u8, size: usize, align: usize) {
        self.lock();
        self.push(at as usize, class(size, align));
        self.unlock();
    }

    fn resize(&self, at: *mut u8, old: usize, new: usize, align: usize) -> *mut u8 {
        // The block may have room for it already.
        if new <= N && new <= MOST && class(new, align) == class(old, align) {
            return at;
        }

        moved(self, at, old, new, align)
    }
}
