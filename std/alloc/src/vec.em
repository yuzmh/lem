// A list that grows. It derefs to a slice, so all that slices can do works on it.

use core::ptr;
use heap::inside;

pub struct Vec<T> {
    // Room for `cap` values, of which the first `len` are there.
    at: *mut T,
    len: usize,
    cap: usize,
}

// Its memory belongs to nobody else, and changes only through `&mut`.
#[unsafe(mem)]
impl Send for Vec<T> {}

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

    // `n` copies of `x`.
    pub fn repeat(x: T, n: usize) -> Self {
        let mut v = Self::with(n);

        for i in 0..n {
            #[unsafe(mem)]
            v.at.at(i).write(T::clone(&x));
            v.len = i + 1;
        }

        v
    }

    // All values of a generator, or of what else `for` can go through.
    pub fn from<G: Iter<T>>(all: G) -> Self {
        let mut v = Self::new();

        for x in all {
            v.push(x);
        }

        v
    }

    // How many values fit before the list needs more memory.
    pub const fn cap(&self) -> usize {
        self.cap
    }

    // Makes room for `more` values behind those that are there.
    #[inline]
    pub fn reserve(&mut self, more: usize) {
        if more > self.cap -% self.len {
            self.grow(more);
        }
    }

    #[inline]
    fn grow(&mut self, more: usize) {
        let (at, cap) = #[unsafe(mem)]
        heap::grown(
            self.at as *mut u8,
            self.cap,
            self.len,
            more,
            __size::<T>(),
            __align::<T>(),
        );

        self.at = at as *mut T;
        self.cap = cap;
    }

    // Gives back the memory that no value needs.
    pub fn shrink(&mut self) {
        let size = __size::<T>();
        let (old, new) = (self.cap * size, self.len * size);

        self.at = #[unsafe(mem)]
        {
            heap::resize(self.at as *mut u8, old, new, __align::<T>()) as *mut T
        };
        self.cap = self.len;
    }

    #[inline]
    pub fn push(&mut self, x: T) {
        if self.len == self.cap {
            self.grow(1);
        }

        #[unsafe(mem)]
        self.at.at(self.len).write(x);
        self.len +%= 1;
    }

    // Takes the last value.
    #[inline]
    pub fn pop(&mut self) -> Option<T> {
        if self.len == 0 {
            return None;
        }

        self.len -%= 1;

        Some(#[unsafe(mem)] self.at.at(self.len).read())
    }

    // Puts a value before the one at `at`.
    #[pre(at <= self.len)]
    pub fn insert(&mut self, at: usize, x: T) {
        self.reserve(1);

        #[unsafe(mem)]
        {
            let to = self.at.at(at);

            __copy(to, to.at(1), self.len - at);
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

            __copy(from.at(1), from, self.len - at);
            x
        }
    }

    // Takes the value at `at`, and puts the last one there. This is faster than `remove`.
    #[pre(at < self.len)]
    pub fn take(&mut self, at: usize) -> T {
        self.len -= 1;

        #[unsafe(mem)]
        {
            ptr::exchange(self.at.at(at), self.at.at(self.len));
            self.at.at(self.len).read()
        }
    }

    // Ends all values from the one at `n` on.
    pub fn trunc(&mut self, n: usize) {
        if n >= self.len {
            return;
        }

        let gone = self.len - n;

        self.len = n;

        #[unsafe(mem)]
        ptr::drop_all(self.at.at(n), gone);
    }

    pub fn clear(&mut self) {
        self.trunc(0);
    }

    // Keeps the values that fit, in their order.
    pub fn keep<F: fn(&T) -> bool>(&mut self, fits: F) {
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

    // Of values that are equal and follow one another, only the first one stays.
    pub fn dedup(&mut self) {
        let n = self.len;

        if n < 2 {
            return;
        }

        let mut kept = 1usize;

        self.len = 0;

        for i in 1..n {
            #[unsafe(mem)]
            {
                let x = self.at.at(i).read();

                if x != *self.at.at(kept - 1) {
                    self.at.at(kept).write(x);
                    kept += 1;
                }
            }
        }

        self.len = kept;
    }

    // Adds a copy of each value of `more`.
    pub fn extend(&mut self, more: &[T]) {
        let n = more.len();

        self.reserve(n);

        let to = #[unsafe(mem)] self.at.at(self.len);

        // The length grows once, so that the loop can become a copy of memory.
        for i in 0..n {
            #[unsafe(mem)]
            to.at(i).write(T::clone(&more[i]));
        }

        self.len +%= n;
    }

    // Makes the list `n` long: more values are copies of `x`, and those too many end.
    pub fn resize(&mut self, n: usize, x: T) {
        if n <= self.len {
            return self.trunc(n);
        }

        self.reserve(n - self.len);

        let to = #[unsafe(mem)] self.at.at(0);

        for i in self.len..n {
            #[unsafe(mem)]
            to.at(i).write(T::clone(&x));
        }

        self.len = n;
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
pub struct Each<T> {
    all: *mut T,
    cap: usize,
    next: usize,
    end: usize,
}

// Its memory belongs to nobody else, and changes only through `&mut`.
#[unsafe(mem)]
impl Send for Each<T> {}

impl Iter<T> for Each<T> {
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
        __slice(self.at, self.len)
    }
}

impl DerefMut for Vec<T> {
    #[inline]
    fn deref_mut(&mut self) -> &mut [T] {
        #[unsafe(mem)]
        __slice_mut(self.at, self.len)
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

inside!(Vec<T>);
