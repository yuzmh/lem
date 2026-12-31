// What slices can do, and so arrays and all that derefs to a slice.


impl [T] {
    pub const fn empty(&self) -> bool {
        self.len() == 0
    }

    pub const fn first(&self) -> Option<&T> {
        self.get(0)
    }

    pub const fn last(&self) -> Option<&T> {
        if self.len() == 0 {
            None
        } else {
            Some(&self[self.len() - 1])
        }
    }

    pub const fn get(&self, at: usize) -> Option<&T> {
        if at < self.len() {
            Some(&self[at])
        } else {
            None
        }
    }

    pub const fn get_mut(&mut self, at: usize) -> Option<&mut T> {
        if at < self.len() {
            Some(&mut self[at])
        } else {
            None
        }
    }

    // The part before `at`, and the part from it on, to change both.
    #[pre(at <= self.len())]
    pub const fn split(&mut self, at: usize) -> (&mut [T], &mut [T]) {
        let n = self.len();
        let all = self as *mut T;

        #[unsafe(mem)]
        (__slice_mut(all, at), __slice_mut(all.at(at), n - at))
    }

    // Parts of `size` elements. The last one may be shorter.
    #[pre(size > 0)]
    pub fn chunks(&self, size: usize) -> impl Iter<&[T]> {
        let mut at = 0usize;

        while at < self.len() {
            let end = at + size.min(self.len() - at);

            yield &self[at..end];
            at = end;
        }
    }

    // All parts of `size` elements in a row.
    #[pre(size > 0)]
    pub fn windows(&self, size: usize) -> impl Iter<&[T]> {
        if size > self.len() {
            return;
        }

        for at in 0..self.len() - size + 1 {
            yield &self[at..at + size];
        }
    }

    // The first index of an element that is equal to `x`.
    pub fn find(&self, x: &T) -> Option<usize> {
        for i in 0..self.len() {
            if self[i] == *x {
                return Some(i);
            }
        }

        None
    }

    pub fn has(&self, x: &T) -> bool {
        self.find(x).some()
    }

    // The first index of an element that fits.
    pub fn pos<F: fn(&T) -> bool>(&self, fits: F) -> Option<usize> {
        for i in 0..self.len() {
            if fits(&self[i]) {
                return Some(i);
            }
        }

        None
    }

    pub fn starts(&self, with: &[T]) -> bool {
        with.len() <= self.len() && self[..with.len()] == *with
    }

    pub fn ends(&self, with: &[T]) -> bool {
        with.len() <= self.len() && self[self.len() - with.len()..] == *with
    }

    // The smallest element, the first one if several are.
    pub fn min(&self) -> Option<&T> {
        let mut best = self.first()?;

        for x in self {
            if *x < *best {
                best = x;
            }
        }

        Some(best)
    }

    // The largest element, the last one if several are.
    pub fn max(&self) -> Option<&T> {
        let mut best = self.first()?;

        for x in self {
            if !(*x < *best) {
                best = x;
            }
        }

        Some(best)
    }

    pub fn fill(&mut self, x: T) {
        for place in self {
            *place = T::clone(&x);
        }
    }

    // Copies all of `from`, which has the same length.
    #[pre(self.len() == from.len())]
    pub fn set(&mut self, from: &[T]) {
        for i in 0..self.len() {
            self[i] = T::clone(&from[i]);
        }
    }

    #[pre(i < self.len() && j < self.len())]
    pub fn swap(&mut self, i: usize, j: usize) {
        let all = self as *mut T;

        #[unsafe(mem)]
        exchange(all.at(i), all.at(j));
    }

    pub fn rev(&mut self) {
        let n = self.len();
        let all = self as *mut T;

        for i in 0..n / 2 {
            #[unsafe(mem)]
            exchange(all.at(i), all.at(n - 1 - i));
        }
    }

    // Searches a sorted slice. `Ok` has the index of an equal element, and `Err` the index at
    // which `x` could be put.
    pub fn search(&self, x: &T) -> Result<usize, usize> {
        self.search_by(|y: &T| y <=> x)
    }

    // The same, with `compare` telling how an element stands to what is searched.
    pub fn search_by<F: fn(&T) -> Ordering>(&self, compare: F) -> Result<usize, usize> {
        let mut low = 0usize;
        let mut high = self.len();

        while low < high {
            let middle = low + (high - low) / 2;

            match compare(&self[middle]) {
                Less => low = middle + 1,
                Greater => high = middle,
                Same => return Ok(middle),
            }
        }

        Err(low)
    }
}

// Exchanges two values, which may be the same one.
#[inline]
#[unsafe(mem)]
pub fn exchange<T>(a: *mut T, b: *mut T) {
    #[unsafe(mem)]
    {
        let held = a.read();

        a.write(b.read());
        b.write(held);
    }
}
