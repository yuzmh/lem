// A queue that grows at both ends: a ring in an array whose size is a power of two.

use core::fmt::Write;

pub struct Deque<T> {
    // Room for `cap` values, of which `len` are there from `head` on, around the end.
    at: *mut T,
    cap: usize,
    head: usize,
    len: usize,
}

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
        let mut cap = self.cap.max(4);

        while cap < need {
            cap *= 2;
        }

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
        to.write("[");

        for i in 0..self.len {
            if i > 0 {
                to.write(", ");
            }

            self[i].debug(to);
        }

        to.write("]");
    }
}
