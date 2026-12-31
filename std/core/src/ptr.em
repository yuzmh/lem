// Memory behind pointers, for the casks that manage it themselves.

pub const fn null<T>() -> *const T {
    0usize as *const T
}

pub const fn null_mut<T>() -> *mut T {
    0usize as *mut T
}

// Ends the `n` values that are there.
#[unsafe(mem)]
pub fn drop_all<T>(at: *mut T, n: usize) {
    #[unsafe(mem)]
    for i in 0..n {
        let gone = at.at(i).read();
    }
}

// Exchanges two values, which may be the same one.
#[inline]
#[unsafe(mem)]
pub const fn exchange<T>(a: *mut T, b: *mut T) {
    #[unsafe(mem)]
    {
        let held = a.read();

        a.write(b.read());
        b.write(held);
    }
}
