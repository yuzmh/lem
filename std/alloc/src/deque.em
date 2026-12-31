// A queue that grows at both ends: a ring in an array whose size is a power of two.

use core::{fmt::{listed, Write}, ptr};

pub struct Deque<T> {
    // Room for `cap` values, of which `len` are there from `head` on, around the end.
    at: *mut T,
    cap: usize,
    head: usize,
    len: usize,
}

// Its memory belongs to nobody else, and changes only through `&mut`.
#[unsafe(mem)]
impl Send for Deque<T> {}

impl Deque<T> {
    // An empty queue, which needs no memory yet.
    pub const fn new() -> Self {
        Self {
            at: heap::nowhere::<T>(),
            cap: 0,
            head: 0,
            len: 0,
        }
    }

    // An empty queue with room for `n` values.
    pub fn with(n: usize) -> Self {
        let mut all = Self::new();

        all.reserve(n);
        all
    }

    // All values of a generator, or of what else `for` can go through, from the front.
    pub fn from<G: Iter<T>>(all: G) -> Self {
        let mut q = Self::new();

        for x in all {
            q.push(x);
        }

        q
    }

    pub const fn len(&self) -> usize {
        self.len
    }

    pub const fn empty(&self) -> bool {
        self.len == 0
    }

    // Makes room for `more` values behind those that are there.
    #[inline]
    pub fn reserve(&mut self, more: usize) {
        if more > self.cap -% self.len {
            self.grow(more);
        }
    }

    #[cold]
    #[inline(never)]
    fn grow(&mut self, more: usize) {
        let need = self.len + more;

        self.moved(need.max(4).next_pow2());
    }

    // Moves the values to a new array of `cap`, from its start on.
    fn moved(&mut self, cap: usize) {
        let to = heap::get::<T>(cap);
        let first = self.len.min(self.cap - self.head);

        #[unsafe(mem)]
        {
            __copy(self.at.at(self.head), to, first);
            __copy(self.at, to.at(first), self.len - first);
            heap::give(self.at, self.cap);
        }

        self.at = to;
        self.cap = cap;
        self.head = 0;
    }

    // All values as one slice, from the front to the back.
    pub fn flat(&mut self) -> &mut [T] {
        if self.head + self.len > self.cap {
            let cap = self.cap;

            self.moved(cap);
        }

        #[unsafe(mem)]
        __slice_mut(self.at.at(self.head), self.len)
    }

    // Puts a value before the one `at` places behind the front.
    #[pre(at <= self.len)]
    pub fn insert(&mut self, at: usize, x: T) {
        // It comes in at the nearer end, and moves to its place.
        if at < self.len / 2 {
            self.push_front(x);

            for i in 0..at {
                self.exchange(i, i + 1);
            }
        } else {
            self.push(x);

            let mut i = self.len - 1;

            while i > at {
                self.exchange(i - 1, i);
                i -= 1;
            }
        }
    }

    // Takes the value `at` places behind the front out.
    #[pre(at < self.len)]
    pub fn remove(&mut self, at: usize) -> T {
        if at < self.len / 2 {
            let mut i = at;

            while i > 0 {
                self.exchange(i - 1, i);
                i -= 1;
            }

            self.pop_front().get()
        } else {
            for i in at..self.len - 1 {
                self.exchange(i, i + 1);
            }

            self.pop().get()
        }
    }

    // Both places hold a value.
    fn exchange(&mut self, i: usize, j: usize) {
        #[unsafe(mem)]
        ptr::exchange(self.place(i), self.place(j));
    }

    // Where the value `i` lies. There has to be room for some.
    #[inline]
    fn place(&self, i: usize) -> *mut T {
        self.at.at(self.head +% i & self.cap -% 1)
    }

    // Adds a value at the back.
    #[inline]
    pub fn push(&mut self, x: T) {
        self.reserve(1);

        #[unsafe(mem)]
        self.place(self.len).write(x);
        self.len +%= 1;
    }

    #[inline]
    pub fn push_front(&mut self, x: T) {
        self.reserve(1);
        self.head = self.head -% 1 & self.cap -% 1;
        self.len +%= 1;

        #[unsafe(mem)]
        self.place(0).write(x);
    }

    // Takes the value at the back.
    #[inline]
    pub fn pop(&mut self) -> Option<T> {
        if self.len == 0 {
            return None;
        }

        self.len -%= 1;

        Some(#[unsafe(mem)] self.place(self.len).read())
    }

    #[inline]
    pub fn pop_front(&mut self) -> Option<T> {
        if self.len == 0 {
            return None;
        }

        let x = #[unsafe(mem)] self.place(0).read();

        self.head = self.head +% 1 & self.cap -% 1;
        self.len -%= 1;

        Some(x)
    }

    // The value `i` places behind the front.
    pub fn get(&self, i: usize) -> Option<&T> {
        if i >= self.len {
            return None;
        }

        #[unsafe(mem)]
        Some(&*self.place(i))
    }

    pub fn get_mut(&mut self, i: usize) -> Option<&mut T> {
        if i >= self.len {
            return None;
        }

        #[unsafe(mem)]
        Some(&mut *self.place(i))
    }

    pub fn first(&self) -> Option<&T> {
        self.get(0)
    }

    pub fn last(&self) -> Option<&T> {
        self.get(self.len -% 1)
    }

    // The values from the front to the back.
    pub fn iter(&self) -> impl Iter<&T> {
        for i in 0..self.len {
            yield &self[i];
        }
    }

    // The same, to change them.
    pub fn iter_mut(&mut self) -> impl Iter<&mut T> {
        for i in 0..self.len {
            #[unsafe(mem)]
            yield &mut *self.at.at(self.head +% i & self.cap -% 1);
        }
    }

    pub fn clear(&mut self) {
        while let Some(_) = self.pop() {}
        self.head = 0;
    }
}

impl Index for Deque<T> {
    #[inline]
    fn index(&self, at: usize) -> &T {
        assert!(at < self.len);

        #[unsafe(mem)]
        &*self.place(at)
    }
}

impl IndexMut for Deque<T> {
    #[inline]
    fn index_mut(&mut self, at: usize) -> &mut T {
        assert!(at < self.len);

        #[unsafe(mem)]
        &mut *self.place(at)
    }
}

impl Drop for Deque<T> {
    fn drop(&mut self) {
        self.clear();

        #[unsafe(mem)]
        heap::give(self.at, self.cap);
    }
}

impl Clone for Deque<T> {
    fn clone(&self) -> Self {
        let mut all = Self::with(self.len);

        for x in self.iter() {
            all.push(T::clone(x));
        }

        all
    }
}

impl Default for Deque<T> {
    fn default() -> Self {
        Self::new()
    }
}

impl Debug for Deque<T> {
    fn debug<W: Write>(&self, to: &mut W) {
        listed(to, "[", self.iter(), "]");
    }
}
