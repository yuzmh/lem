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
