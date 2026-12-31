// The memory of the library for C.

use core::{mem::align_up, ptr};
use heap::moved;

#[when(libc)]
pub struct Libc {}

#[when(libc)]
extern "C" {
    fn malloc(size: usize) -> *mut u8;
    fn realloc(at: *mut u8, size: usize) -> *mut u8;

    #[name("free")]
    fn release(at: *mut u8);
}

// What `malloc` aligns all memory to.
#[when(libc)]
const USUAL: usize = 2 * size_of::<usize>();

#[when(libc)]
impl Alloc for Libc {
    #[inline]
    fn alloc(&self, size: usize, align: usize) -> *mut u8 {
        if align > USUAL {
            return aligned(size, align);
        }

        #[unsafe(ffi)]
        malloc(size)
    }

    #[inline]
    fn free(&self, at: *mut u8, size: usize, align: usize) {
        #[unsafe(mem, ffi)]
        if align > USUAL {
            release((at as *mut *mut u8).at(0 -% 1).read());
        } else {
            release(at);
        }
    }

    // `realloc` often grows an area where it is, without a copy.
    #[inline]
    fn resize(&self, at: *mut u8, old: usize, new: usize, align: usize) -> *mut u8 {
        if align > USUAL {
            return moved(self, at, old, new, align);
        }

        #[unsafe(ffi)]
        realloc(at, new)
    }
}

// More memory than asked for, with the address of all of it before the part that is used.
#[when(libc)]
#[cold]
fn aligned(size: usize, align: usize) -> *mut u8 {
    let more = align + size_of::<usize>();

    if size > usize::max_value() - more {
        return ptr::null_mut::<u8>();
    }

    let all = #[unsafe(ffi)] malloc(size + more);

    if ptr::is_null(all) {
        return all;
    }

    let from = all as usize + size_of::<usize>();
    let at = all.at(align_up(from, align) - all as usize);

    #[unsafe(mem)]
    (at as *mut *mut u8).at(0 -% 1).write(all);

    at
}
