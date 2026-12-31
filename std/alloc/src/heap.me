// Where memory comes from, and how the types of this cask ask for it.

use core::ptr;

// `Box`, `Rc`, `Vec` and `Str` compare, hash and show as the `of` in them. They also compare with
// one, as `name == "a"` for a `Str`: a reference to the whole becomes one to what is in it.
pub macro inside(t: Type, of: Type) -> Items {
    quote {
        impl Equal for $t {
            fn equal(&self, other: &$of) -> bool {
                **self == *other
            }
        }

        impl Order for $t {
            fn order(&self, other: &$of) -> Ordering {
                **self <=> *other
            }
        }

        impl Hash for $t {
            fn hash(&self, seed: u64) -> u64 {
                (**self).hash(seed)
            }
        }

        impl Debug for $t {
            fn debug<W: core::fmt::Write>(&self, to: &mut W) {
                (**self).debug(to);
            }
        }
    }
}

// What can give memory. `align` is a power of two, and `size` is never 0. The address is null if
// there is no memory left. `resize` and `free` get the size and the alignment from before.
#[alloc]
pub trait Alloc {
    fn alloc(&self, size: usize, align: usize) -> *mut u8;

    // Gives the area at `at` the size `new`, in place or somewhere else. The old one stays if
    // there is no memory left. An allocator that can do better than a new area has its own.
    fn resize(&self, at: *mut u8, old: usize, new: usize, align: usize) -> *mut u8 {
        moved(self, at, old, new, align)
    }

    // Takes back what `alloc` or `resize` gave.
    fn free(&self, at: *mut u8, size: usize, align: usize);
}

// A `resize` by a new area and a copy, for an allocator that cannot do better.
pub fn moved<A: Alloc>(by: &A, at: *mut u8, old: usize, new: usize, align: usize) -> *mut u8 {
    let to = by.alloc(new, align);

    if to as usize != 0 {
        #[unsafe(mem)]
        __copy(at, to, old.min(new));
        by.free(at, old, align);
    }

    to
}

// What gives all memory, unless the program has a static with `#[global]` itself.
#[when(libc)]
#[global]
pub static GLOBAL: libc::Libc = libc::Libc {};

// Without a library for C, it is a static of the program: 1 MiB in WebAssembly, 64 KiB on a
// microcontroller, and 1 KiB with addresses of 16 bits.
#[when(!libc && (arch == "wasm32" || arch == "wasm64"))]
#[global]
pub static GLOBAL: free::Heap<1048576> = free::Heap::new();

#[when(!libc && word == "16")]
#[global]
pub static GLOBAL: free::Heap<1024> = free::Heap::new();

#[when(!libc && word != "16" && arch != "wasm32" && arch != "wasm64")]
#[global]
pub static GLOBAL: free::Heap<65536> = free::Heap::new();

// The bytes of `n` values of `size`. They have to fit into half of all addresses.
pub fn bytes(n: usize, size: usize) -> usize {
    let (all, over) = __mul_over(n, size);

    if over || all > usize::MAX / 2 {
        panic!();
    }

    all
}

// An address for values without a size. Nothing is read or written there.
pub const fn nowhere<T>() -> *mut T {
    __align::<T>() as *mut T
}

// Memory of `size` bytes. It ends the program if there is none left.
fn take(size: usize, align: usize) -> *mut u8 {
    if size == 0 {
        return align as *mut u8;
    }

    let at = GLOBAL.alloc(size, align);

    if at as usize == 0 {
        panic!();
    }

    at
}

// Memory for `n` values of `T`.
pub fn get<T>(n: usize) -> *mut T {
    take(bytes(n, __size::<T>()), __align::<T>()) as *mut T
}

// Gives the area of `old` bytes at `at` the size `new`, and keeps what is there.
#[unsafe(mem)]
pub fn resize(at: *mut u8, old: usize, new: usize, align: usize) -> *mut u8 {
    if old == 0 {
        return take(new, align);
    }

    if new == 0 {
        #[unsafe(mem)]
        give_bytes(at, old, align);

        return align as *mut u8;
    }

    let to = GLOBAL.resize(at, old, new, align);

    if to as usize == 0 {
        panic!();
    }

    to
}

// Room for `more` values of `size` bytes behind the `len` that are there: twice as much as there
// was, or more, so that adding one costs the same on average. It is one function for all types.
#[cold]
#[inline(never)]
#[unsafe(mem)]
pub fn grown(
    at: *mut u8,
    cap: usize,
    len: usize,
    more: usize,
    size: usize,
    align: usize,
) -> (*mut u8, usize) {
    let to = (len + more).max(__add_sat(cap, cap)).max(4);

    #[unsafe(mem)]
    (resize(at, cap * size, bytes(to, size), align), to)
}

// Gives back what `get` or `resize` returned for `n` values.
#[unsafe(mem)]
pub fn give<T>(at: *mut T, n: usize) {
    #[unsafe(mem)]
    give_bytes(at as *mut u8, n * __size::<T>(), __align::<T>());
}

// The same for `size` bytes.
#[unsafe(mem)]
pub fn give_bytes(at: *mut u8, size: usize, align: usize) {
    if size != 0 {
        GLOBAL.free(at, size, align);
    }
}
