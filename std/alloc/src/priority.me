// A queue that gives the largest value first: a binary heap in a `Vec`.

pub struct Priority<T> {
    // Each value is not less first than the two at twice its index and one and two more.
    all: Vec<T>,
    // The smallest comes first.
    low: bool,
}

impl Priority<T> {
    // An empty queue that gives the largest value first.
    pub const fn new() -> Self {
        Self { all: Vec::new(), low: false }
    }

    // One that gives the smallest value first.
    pub const fn lowest() -> Self {
        Self { all: Vec::new(), low: true }
    }

    pub fn len(&self) -> usize {
        self.all.len()
    }

    pub fn empty(&self) -> bool {
        self.all.empty()
    }

    pub fn reserve(&mut self, more: usize) {
        self.all.reserve(more);
    }

    pub fn clear(&mut self) {
        self.all.clear();
    }

    // Whether the value at `i` comes before that at `j`.
    #[inline]
    fn first(&self, i: usize, j: usize) -> bool {
        if self.low { self.all[i] < self.all[j] } else { self.all[j] < self.all[i] }
    }

    pub fn push(&mut self, x: T) {
        let mut i = self.all.len();

        self.all.push(x);

        while i > 0 && self.first(i, (i - 1) / 2) {
            self.all.swap(i, (i - 1) / 2);
            i = (i - 1) / 2;
        }
    }

    // The value that comes first, which stays.
    pub fn peek(&self) -> Option<&T> {
        self.all.first()
    }

    // Takes the value that comes first.
    pub fn pop(&mut self) -> Option<T> {
        if self.all.empty() {
            return None;
        }

        let top = self.all.take(0);
        let n = self.all.len();
        let mut i = 0usize;

        while 2 * i + 1 < n {
            let mut next = 2 * i + 1;

            if next + 1 < n && self.first(next + 1, next) {
                next += 1;
            }

            if !self.first(next, i) {
                break;
            }

            self.all.swap(i, next);
            i = next;
        }

        Some(top)
    }
}

impl Default for Priority<T> {
    fn default() -> Self {
        Self::new()
    }
}
