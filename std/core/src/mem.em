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

// The same for a value behind a reference, which can be an object, a slice or a text.
#[native]
pub const fn size_of_val<T>(x: &T) -> usize;

#[native]
pub const fn align_of_val<T>(x: &T) -> usize;

// Ends the value at `at`, which can be an object. Needs `unsafe(mem)`.
#[native]
pub const fn drop_at<T>(at: *mut T);

// A slice of `n` elements from a pointer to the first one. Needs `unsafe(mem)`.
#[native]
pub const fn slice_of<T>(at: *const T, n: usize) -> &[T];

#[native]
pub const fn slice_mut<T>(at: *mut T, n: usize) -> &mut [T];

// Bytes that are UTF-8 as a text. Needs `unsafe(mem)`, and `utf8::check` is the safe way.
#[native]
pub const fn text_of(bytes: &[u8]) -> &str;

// The bytes of a number as another one of the same size, or as a `u64`.
#[native]
pub const fn bits<U>(x: U) -> U;

// 1 if two values are the same when their bytes are, 2 if the first byte that differs also tells
// the order, and 0 for all other types.
#[native]
pub const fn plain<T>() -> u32;

// An array whose elements are anything until they are set. Needs `unsafe(mem)`.
#[native]
pub const fn unset<T>() -> T;

// Compares two areas of `n` bytes: below 0 if the first one is less, and 0 if they are the same.
// Needs `unsafe(mem)`.
#[native]
pub const fn compare(a: *const u8, b: *const u8, n: usize) -> i32;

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

// Returns `x`, but the optimizer knows nothing about it, so a bench can keep its work:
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
pub const fn align_up(n: usize, align: usize) -> usize {
    (n + (align - 1)) & !(align - 1)
}
