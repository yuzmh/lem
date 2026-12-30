// A list that grows.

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

    pub const fn len(&self) -> usize {
        self.len
    }

    // How many values fit before the list needs more memory.
    pub const fn capacity(&self) -> usize {
        self.cap
    }

    pub const fn isempty(&self) -> bool {
        self.len == 0
    }

    // The values as a slice.
    pub fn all(&self) -> &[T] {
        #[unsafe(mem)]
        slice_of(self.at, self.len)
    }

    pub fn allmut(&mut self) -> &mut [T] {
        #[unsafe(mem)]
        slice_mut(self.at, self.len)
    }

    // Makes room for `more` values behind those that are there.
    pub fn reserve(&mut self, more: usize) {
        if more > self.cap - self.len {
            self.grow(more);
        }
    }

    #[cold]
    #[noinline]
    fn grow(&mut self, more: usize) {
        // Twice the room each time, so that a `push` costs the same on average.
        self.setcap((self.len + more).max(self.cap * 2).max(4));
    }

    // Gives back the memory that no value needs.
    pub fn shrink(&mut self) {
        self.setcap(self.len);
    }

    #[pre(cap >= self.len)]
    fn setcap(&mut self, cap: usize) {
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
    pub fn swapremove(&mut self, at: usize) -> T {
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
            ptr::dropall(self.all.at(self.next), self.end - self.next);
            heap::give(self.all, self.cap);
        }
    }
}

impl Drop for Vec<T> {
    fn drop(&mut self) {
        #[unsafe(mem)]
        {
            ptr::dropall(self.at, self.len);
            heap::give(self.at, self.cap);
        }
    }
}

impl Index for Vec<T> {
    fn index(&self, at: usize) -> &T {
        &self.all()[at]
    }
}

impl IndexMut for Vec<T> {
    fn indexmut(&mut self, at: usize) -> &mut T {
        &mut self.allmut()[at]
    }
}

impl Clone for Vec<T> {
    fn clone(&self) -> Self {
        let mut v = Self::with(self.len);

        v.extend(self.all());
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
        *self.all() == *other.all()
    }
}

impl Order for Vec<T> {
    fn order(&self, other: &Self) -> Ordering {
        *self.all() <=> *other.all()
    }
}

impl Hash for Vec<T> {
    fn hash(&self, seed: u64) -> u64 {
        self.all().hash(seed)
    }
}

impl Debug for Vec<T> {
    fn debug<W: Write>(&self, to: &mut W) {
        self.all().debug(to);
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
