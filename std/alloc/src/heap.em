// Where memory comes from, and how the types of this cask ask for it.

use core::ptr;

// `Box`, `Rc`, `Vec` and `String` compare, hash and show as what is in them.
pub macro inside(t: Type) -> Items {
    quote {
        impl Equal for $t {
            fn equal(&self, other: &Self) -> bool {
                **self == **other
            }
        }

        impl Order for $t {
            fn order(&self, other: &Self) -> Ordering {
                **self <=> **other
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

    if !ptr::is_null(to) {
        #[unsafe(mem)]
        ptr::copy(at, to, old.min(new));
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

// The size of `n` values. It has to fit into half of all addresses.
fn bytes<T>(n: usize) -> usize {
    let (size, over) = n.overflowing_mul(size_of::<T>());

    if over || size > usize::max_value() / 2 {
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
    let size = bytes::<T>(n);

    if size == 0 {
        return nowhere::<T>();
    }

    let at = GLOBAL.alloc(size, align_of::<T>());

    if ptr::is_null(at) {
        panic!();
    }

    at as *mut T
}

// Makes room for `new` values where `old` ones fit, and keeps what is there.
#[unsafe(mem)]
pub fn resize<T>(at: *mut T, old: usize, new: usize) -> *mut T {
    let from = old * size_of::<T>();
    let size = bytes::<T>(new);

    if from == 0 {
        return get::<T>(new);
    }

    if size == 0 {
        #[unsafe(mem)]
        give(at, old);

        return nowhere::<T>();
    }

    let to = GLOBAL.resize(at as *mut u8, from, size, align_of::<T>());

    if ptr::is_null(to) {
        panic!();
    }

    to as *mut T
}

// Gives back what `get` or `resize` returned for `n` values.
#[unsafe(mem)]
pub fn give<T>(at: *mut T, n: usize) {
    #[unsafe(mem)]
    give_bytes(at as *mut u8, n * size_of::<T>(), align_of::<T>());
}

// The same for `size` bytes.
#[unsafe(mem)]
pub fn give_bytes(at: *mut u8, size: usize, align: usize) {
    if size != 0 {
        GLOBAL.free(at, size, align);
    }
}
