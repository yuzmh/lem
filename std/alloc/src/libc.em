// The memory of the library for C.

use core::{mem::align_up, ptr};
use heap::moved;

#[when(libc)]
use os::heap as c;

#[when(libc)]
pub struct Libc {}

// What `malloc` aligns all memory to.
#[when(libc)]
const USUAL: usize = 2 * __size::<usize>();

#[when(libc)]
impl Alloc for Libc {
    #[inline]
    fn alloc(&self, size: usize, align: usize) -> *mut u8 {
        if align > USUAL {
            return aligned(size, align);
        }

        #[unsafe(ffi)]
        c::malloc(size)
    }

    #[inline]
    fn free(&self, at: *mut u8, size: usize, align: usize) {
        #[unsafe(mem, ffi)]
        if align > USUAL {
            c::free((at as *mut *mut u8).at(0 -% 1).read());
        } else {
            c::free(at);
        }
    }

    // `realloc` often grows an area where it is, without a copy.
    #[inline]
    fn resize(&self, at: *mut u8, old: usize, new: usize, align: usize) -> *mut u8 {
        if align > USUAL {
            return moved(self, at, old, new, align);
        }

        #[unsafe(ffi)]
        c::realloc(at, new)
    }
}

// More memory than asked for, with the address of all of it before the part that is used.
#[when(libc)]
#[cold]
fn aligned(size: usize, align: usize) -> *mut u8 {
    let more = align + __size::<usize>();

    if size > usize::MAX - more {
        return ptr::null_mut::<u8>();
    }

    let all = #[unsafe(ffi)] c::malloc(size + more);

    if all as usize == 0 {
        return all;
    }

    let from = all as usize + __size::<usize>();
    let at = all.at(align_up(from, align) - all as usize);

    #[unsafe(mem)]
    (at as *mut *mut u8).at(0 -% 1).write(all);

    at
}
