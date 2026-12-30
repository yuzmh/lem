// Where memory comes from.

use core::ptr;

// What can give memory. `align` is a power of two, and `size` is never 0. The address is null if
// there is no memory left.
#[alloc]
pub trait Alloc {
    fn alloc(&self, size: usize, align: usize) -> *mut u8;

    // Moves what is at `at` to an area of the size `new`, which may be the same one.
    fn resize(&self, at: *mut u8, old: usize, new: usize, align: usize) -> *mut u8;

    // Takes back what `alloc` or `resize` gave for the same size.
    fn free(&self, at: *mut u8, size: usize, align: usize);
}

// The memory of the library for C.
#[when(libc)]
pub struct System {}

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
impl Alloc for System {
    fn alloc(&self, size: usize, align: usize) -> *mut u8 {
        #[unsafe(ffi)]
        if align <= USUAL {
            malloc(size)
        } else {
            aligned(size, align)
        }
    }

    fn resize(&self, at: *mut u8, old: usize, new: usize, align: usize) -> *mut u8 {
        if align <= USUAL {
            return #[unsafe(ffi)] realloc(at, new);
        }

        moved(self, at, old, new, align)
    }

    fn free(&self, at: *mut u8, size: usize, align: usize) {
        #[unsafe(mem, ffi)]
        if align <= USUAL {
            release(at);
        } else {
            release((at as *mut *mut u8).at(0 -% 1).read());
        }
    }
}

// More memory than needed, with the address of all of it before the part that is used.
#[when(libc)]
fn aligned(size: usize, align: usize) -> *mut u8 {
    let more = align + size_of::<usize>();

    if size > usize::maxvalue() - more {
        return ptr::nullmut::<u8>();
    }

    let all = #[unsafe(ffi)] malloc(size + more);

    if ptr::isnull(all) {
        return all;
    }

    let from = all as usize + size_of::<usize>();
    let at = all.at(core::mem::alignup(from, align) - all as usize);

    #[unsafe(mem)]
    (at as *mut *mut u8).at(0 -% 1).write(all);

    at
}

// What gives all memory, unless the program has a static with `#[global]` itself.
#[when(libc)]
#[global]
pub static GLOBAL: System = System {};

// Without a library for C, the program has to say where memory comes from.
#[when(!libc)]
pub struct Nothing {}

#[when(!libc)]
#[global]
pub static GLOBAL: Nothing = Nothing {};

// A `resize` for an allocator that has no better one.
pub fn moved<A: Alloc>(by: &A, at: *mut u8, old: usize, new: usize, align: usize) -> *mut u8 {
    let to = by.alloc(new, align);

    if !ptr::isnull(to) {
        #[unsafe(mem)]
        ptr::copy(at, to, old.min(new));
        by.free(at, old, align);
    }

    to
}

// The size of `n` values. It has to fit into half of all addresses.
fn sizeof<T>(n: usize) -> usize {
    let (size, isover) = n.overflowingmul(size_of::<T>());

    if isover || size > usize::maxvalue() / 2 {
        panic!();
    }

    size
}

// An address for values without a size. Nothing is read or written there.
pub const fn nowhere<T>() -> *mut T {
    align_of::<T>() as *mut T
}

// Memory for `n` values of `T`. It ends the program if there is none left.
pub fn get<T>(n: usize) -> *mut T {
    let size = sizeof::<T>(n);

    if size == 0 {
        return nowhere::<T>();
    }

    let at = GLOBAL.alloc(size, align_of::<T>());

    if ptr::isnull(at) {
        panic!();
    }

    at as *mut T
}

// Makes room for `new` values where `old` ones fit, and keeps what is there.
#[unsafe(mem)]
pub fn resize<T>(at: *mut T, old: usize, new: usize) -> *mut T {
    let from = old * size_of::<T>();
    let size = sizeof::<T>(new);

    if from == 0 {
        return get::<T>(new);
    }

    if size == 0 {
        #[unsafe(mem)]
        give(at, old);

        return nowhere::<T>();
    }

    let to = GLOBAL.resize(at as *mut u8, from, size, align_of::<T>());

    if ptr::isnull(to) {
        panic!();
    }

    to as *mut T
}

// Gives back what `get` or `resize` returned for `n` values.
#[unsafe(mem)]
pub fn give<T>(at: *mut T, n: usize) {
    if n * size_of::<T>() != 0 {
        GLOBAL.free(at as *mut u8, n * size_of::<T>(), align_of::<T>());
    }
}
