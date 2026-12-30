// Memory behind pointers, for the casks that manage it themselves.

pub const fn null<T>() -> *const T {
    #[unsafe(mem)]
    zero::<*const T>()
}

pub const fn nullmut<T>() -> *mut T {
    #[unsafe(mem)]
    zero::<*mut T>()
}

pub fn isnull<T>(at: *const T) -> bool {
    at as usize == 0
}

// Moves `n` values from `from` to `to`. The two areas may overlap. What was at `to` does not end.
#[unsafe(mem)]
pub fn copy<T>(from: *const T, to: *mut T, n: usize) {
    #[unsafe(mem)]
    {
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
}

// Writes a copy of `x` to each of `n` places.
#[unsafe(mem)]
pub fn fill<T: Copy>(to: *mut T, n: usize, x: T) {
    #[unsafe(mem)]
    for i in 0..n {
        to.at(i).write(x);
    }
}

// Exchanges `n` values of two areas, which must not overlap.
#[unsafe(mem)]
pub fn swap<T>(a: *mut T, b: *mut T, n: usize) {
    #[unsafe(mem)]
    for i in 0..n {
        let held = a.at(i).read();

        a.at(i).write(b.at(i).read());
        b.at(i).write(held);
    }
}

// Ends the `n` values that are there.
#[unsafe(mem)]
pub fn dropall<T>(at: *mut T, n: usize) {
    #[unsafe(mem)]
    for i in 0..n {
        let gone = at.at(i).read();
    }
}
