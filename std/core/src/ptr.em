// Memory behind pointers, for the casks that manage it themselves.

pub const fn null<T>() -> *const T {
    0usize as *const T
}

pub const fn null_mut<T>() -> *mut T {
    0usize as *mut T
}

pub fn is_null<T>(at: *const T) -> bool {
    at as usize == 0
}

// Moves `n` values from `from` to `to`. The two areas may overlap. What was at `to` does not end.
#[unsafe(mem)]
pub fn copy<T>(from: *const T, to: *mut T, n: usize) {
    #[unsafe(mem)]
    if to as usize <= from as usize {
        for i in 0..n {
            to.at(i).write(from.at(i).read());
        }
    } else {
        let mut i = n;

        while i > 0 {
            i -= 1;
            to.at(i).write(from.at(i).read());
        }
    }
}

// Ends the `n` values that are there.
#[unsafe(mem)]
pub fn drop_all<T>(at: *mut T, n: usize) {
    #[unsafe(mem)]
    for i in 0..n {
        let gone = at.at(i).read();
    }
}
