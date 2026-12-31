// A list that grows. It derefs to a slice, so all that slices can do works on it.

use core::{fmt::Write, ptr};

#[inv(self.len <= self.cap)]
pub struct Vec<T> {
    at: *mut T,
    len: usize,
    cap: usize,
}

impl Vec<T> {
    // An empty list, which needs no memory yet.
    pub const fn new() -> Self {
        Self {
            at: heap::nowhere::<T>(),
            len: 0,
            cap: 0,
        }
    }

    // An empty list with room for `cap` values.
    pub fn with(cap: usize) -> Self {
        Self {
            at: heap::get::<T>(cap),
            len: 0,
            cap,
        }
    }

    // The values of an array.
    pub fn of<N: usize>(all: [T; N]) -> Self {
        let at = heap::get::<T>(N);

        #[unsafe(mem)]
        (at as *mut [T; N]).write(all);

        Self { at, len: N, cap: N }
    }

    // All values of a generator, or of what else `for` can go through.
    pub fn from<G: gen<T>>(all: G) -> Self {
        let mut v = Self::new();

        for x in all {
            v.push(x);
        }

        v
    }

    // How many values fit before the list needs more memory.
    pub const fn capacity(&self) -> usize {
        self.cap
    }

    // Makes room for `more` values behind those that are there.
    #[inline]
    pub fn reserve(&mut self, more: usize) {
        if more > self.cap - self.len {
            self.grow(more);
        }
    }

    #[cold]
    #[inline(never)]
    #[post(self.cap - self.len >= more)]
    fn grow(&mut self, more: usize) {
        // Twice the room each time, so that a `push` costs the same on average.
        self.set_capacity((self.len + more).max(self.cap.saturating_mul(2)).max(4));
    }

    // Gives back the memory that no value needs.
    pub fn shrink(&mut self) {
        self.set_capacity(self.len);
    }

    #[pre(cap >= self.len)]
    fn set_capacity(&mut self, cap: usize) {
        self.at = #[unsafe(mem)] heap::resize(self.at, self.cap, cap);
        self.cap = cap;
    }

    #[inline]
    pub fn push(&mut self, x: T) {
        if self.len == self.cap {
            self.grow(1);
        }

        #[unsafe(mem)]
        self.at.at(self.len).write(x);
        self.len += 1;
    }

    // Takes the last value.
    #[inline]
    pub fn pop(&mut self) -> Option<T> {
        if self.len == 0 {
            return None;
        }

        self.len -= 1;

        Some(#[unsafe(mem)] self.at.at(self.len).read())
    }

    // Puts a value before the one at `at`.
    #[pre(at <= self.len)]
    pub fn insert(&mut self, at: usize, x: T) {
        self.reserve(1);

        #[unsafe(mem)]
        {
            let to = self.at.at(at);

            ptr::copy(to, to.at(1), self.len - at);
            to.write(x);
        }

        self.len += 1;
    }

    // Takes the value at `at`, and moves those behind it.
    #[pre(at < self.len)]
    pub fn remove(&mut self, at: usize) -> T {
        self.len -= 1;

        #[unsafe(mem)]
        {
            let from = self.at.at(at);
            let x = from.read();

            ptr::copy(from.at(1), from, self.len - at);
            x
        }
    }

    // Takes the value at `at`, and puts the last one there. This is faster than `remove`.
    #[pre(at < self.len)]
    pub fn swap_remove(&mut self, at: usize) -> T {
        self.len -= 1;

        #[unsafe(mem)]
        {
            let from = self.at.at(at);
            let x = from.read();

            if at != self.len {
                from.write(self.at.at(self.len).read());
            }

            x
        }
    }

    // Ends all values from the one at `n` on.
    pub fn truncate(&mut self, n: usize) {
        while self.len > n {
            self.pop();
        }
    }

    pub fn clear(&mut self) {
        self.truncate(0);
    }

    // Keeps the values that fit, in their order.
    pub fn retain<F: fn(&T) -> bool>(&mut self, fits: F) {
        let n = self.len;
        let mut kept = 0usize;

        // If `fits` ended the program, no value would be there twice.
        self.len = 0;

        for i in 0..n {
            #[unsafe(mem)]
            {
                let x = self.at.at(i).read();

                if fits(&x) {
                    self.at.at(kept).write(x);
                    kept += 1;
                }
            }
        }

        self.len = kept;
    }

    // Adds a copy of each value of `more`.
    pub fn extend(&mut self, more: &[T]) {
        self.reserve(more.len());

        for x in more {
            self.push(x.clone());
        }
    }

    // Moves the values out, one after another.
    pub fn each(self) -> Each<T> {
        let mut all = self;
        let each = Each {
            all: all.at,
            cap: all.cap,
            next: 0,
            end: all.len,
        };

        all.len = 0;
        all.cap = 0;
        each
    }
}

// The values of a list that is gone.
#[inv(self.next <= self.end)]
pub struct Each<T> {
    all: *mut T,
    cap: usize,
    next: usize,
    end: usize,
}

impl Iter for Each<T> {
    fn next(&mut self) -> Option<T> {
        if self.next == self.end {
            return None;
        }

        self.next += 1;

        Some(#[unsafe(mem)] self.all.at(self.next - 1).read())
    }
}

impl Drop for Each<T> {
    fn drop(&mut self) {
        #[unsafe(mem)]
        {
            ptr::drop_all(self.all.at(self.next), self.end - self.next);
            heap::give(self.all, self.cap);
        }
    }
}

impl Deref for Vec<T> {
    #[inline]
    fn deref(&self) -> &[T] {
        #[unsafe(mem)]
        slice_of(self.at, self.len)
    }
}

impl DerefMut for Vec<T> {
    #[inline]
    fn deref_mut(&mut self) -> &mut [T] {
        #[unsafe(mem)]
        slice_mut(self.at, self.len)
    }
}

impl Drop for Vec<T> {
    fn drop(&mut self) {
        #[unsafe(mem)]
        {
            ptr::drop_all(self.at, self.len);
            heap::give(self.at, self.cap);
        }
    }
}

impl Clone for Vec<T> {
    fn clone(&self) -> Self {
        let mut v = Self::with(self.len);

        v.extend(self);
        v
    }
}

impl Default for Vec<T> {
    fn default() -> Self {
        Self::new()
    }
}

impl Equal for Vec<T> {
    fn equal(&self, other: &Self) -> bool {
        **self == **other
    }
}

impl Order for Vec<T> {
    fn order(&self, other: &Self) -> Ordering {
        **self <=> **other
    }
}

impl Hash for Vec<T> {
    fn hash(&self, seed: u64) -> u64 {
        (**self).hash(seed)
    }
}

impl Debug for Vec<T> {
    fn debug<W: Write>(&self, to: &mut W) {
        (**self).debug(to);
    }
}

// A `Vec` with these values: `list!(1, 2, 3)`.
pub macro list(all: [Expr]) -> Expr {
    let mut values = quote {};

    for i in 0..all.len() {
        values = values + all[i];
    }

    quote { Vec::of([$values]) }
}
