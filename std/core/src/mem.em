// Memory, and what only the compiler can do.

// The end of a value: its function runs when the value has no owner any more.
#[drop]
pub trait Drop { fn drop(&mut self); }

// The bytes of a `T`, and what its address is a multiple of.
#[native]
pub const fn size_of<T>() -> usize;
#[native]
pub const fn align_of<T>() -> usize;

// A slice of `n` elements from a pointer to the first one. Needs `unsafe(mem)`.
#[native]
pub const fn slice_of<T>(at: *const T, n: usize) -> &[T];
#[native]
pub const fn slice_mut<T>(at: *mut T, n: usize) -> &mut [T];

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
pub const fn swap<T>(at: &mut T, new: T) -> T {
    #[unsafe(mem)]
    {
        let to = at as *mut T;
        let old = to.read();

        to.write(new);
        old
    }
}
