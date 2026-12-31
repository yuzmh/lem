// Memory.

// The end of a value: its function runs when the value has no owner any more.
#[drop]
pub trait Drop {
    fn drop(&mut self);
}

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
