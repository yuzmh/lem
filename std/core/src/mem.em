// Memory, and what only the compiler can do.

// The end of a value: its function runs when the value has no owner any more.
#[drop]
pub trait Drop {
    fn drop(&mut self);
}

// The bytes of a `T`.
#[native]
pub const fn size_of<T>() -> usize;

// What the address of a `T` is a multiple of.
#[native]
pub const fn align_of<T>() -> usize;

// A slice of `n` elements from a pointer to the first one. Needs `unsafe(mem)`.
#[native]
pub const fn slice_of<T>(at: *const T, n: usize) -> &[T];

#[native]
pub const fn slice_mut<T>(at: *mut T, n: usize) -> &mut [T];

// Bytes that are UTF-8 as a text. Needs `unsafe(mem)`, and `utf8::check` is the safe way.
#[native]
pub const fn text_of(bytes: &[u8]) -> &str;

// A number or a pointer whose bytes are zeros. Needs `unsafe(mem)`.
#[native]
pub const fn zero<T>() -> T;

// The bytes of a number as another one of the same size, or as a `u64`.
#[native]
pub const fn bits<U>(x: U) -> U;

// The number of the variant that an enum has.
#[native]
pub const fn tag<T>(x: &T) -> u32;

// Puts `new` into a place, and returns what was there.
pub const fn replace<T>(at: &mut T, new: T) -> T {
    #[unsafe(mem)]
    {
        let to = at as *mut T;
        let old = to.read();

        to.write(new);
        old
    }
}

// Exchanges the values of two places.
pub const fn swap<T>(a: &mut T, b: &mut T) {
    #[unsafe(mem)]
    {
        let x = a as *mut T;
        let y = b as *mut T;
        let held = x.read();

        x.write(y.read());
        y.write(held);
    }
}

// Takes the value out of a place, and leaves the one to begin with.
pub fn take<T>(at: &mut T) -> T {
    replace(at, T::default())
}

// Returns `x`, but the optimizer knows nothing about it. A bench keeps its work with this:
// `keep(sum(keep(100)))`.
#[inline]
pub fn keep<T>(x: T) -> T {
    let at = &x as *const T;

    #[unsafe(asm)]
    asm!("", in("any") at, clobber("memory"));

    x
}

// The first multiple of `align`, a power of two, that is not below `n`.
#[pre(align != 0 && align & (align - 1) == 0)]
pub const fn alignup(n: usize, align: usize) -> usize {
    (n + (align - 1)) & !(align - 1)
}
