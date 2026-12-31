// What slices can do, and so arrays and all that derefs to a slice.

use mem::slice_mut;
use sort::quick;

impl [T] {
    pub const fn is_empty(&self) -> bool {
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
    pub const fn split_at_mut(&mut self, at: usize) -> (&mut [T], &mut [T]) {
        let n = self.len();
        let all = self as *mut T;

        #[unsafe(mem)]
        (slice_mut(all, at), slice_mut(all.at(at), n - at))
    }

    // Parts of `size` elements. The last one may be shorter.
    #[pre(size > 0)]
    pub fn chunks(&self, size: usize) -> gen<&[T]> {
        let mut at = 0usize;

        while at < self.len() {
            let end = at + size.min(self.len() - at);

            yield &self[at..end];
            at = end;
        }
    }

    // All parts of `size` elements in a row.
    #[pre(size > 0)]
    pub fn windows(&self, size: usize) -> gen<&[T]> {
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

    pub fn contains(&self, x: &T) -> bool {
        self.find(x).is_some()
    }

    // The first index of an element that fits.
    pub fn position<F: fn(&T) -> bool>(&self, fits: F) -> Option<usize> {
        for i in 0..self.len() {
            if fits(&self[i]) {
                return Some(i);
            }
        }

        None
    }

    pub fn starts_with(&self, with: &[T]) -> bool {
        with.len() <= self.len() && self[..with.len()] == *with
    }

    pub fn ends_with(&self, with: &[T]) -> bool {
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
            *place = x.clone();
        }
    }

    // Copies all of `from`, which has the same length.
    #[pre(self.len() == from.len())]
    pub fn copy_from(&mut self, from: &[T]) {
        for i in 0..self.len() {
            self[i] = from[i].clone();
        }
    }

    #[pre(i < self.len() && j < self.len())]
    pub fn swap(&mut self, i: usize, j: usize) {
        let all = self as *mut T;

        #[unsafe(mem)]
        {
            let held = all.at(i).read();

            all.at(i).write(all.at(j).read());
            all.at(j).write(held);
        }
    }

    pub fn reverse(&mut self) {
        let n = self.len();

        for i in 0..n / 2 {
            self.swap(i, n - 1 - i);
        }
    }

    // Sorts from small to large. No memory is taken, and elements that are the same may change
    // places.
    pub fn sort(&mut self) {
        self.sort_by(|x: &T, y: &T| *x < *y);
    }

    // Sorts so that no element is `before` one in front of it.
    pub fn sort_by<F: fn(&T, &T) -> bool>(&mut self, before: F) {
        let n = self.len();

        if n < 2 {
            return;
        }

        // One pass over the elements: input in order, or in the opposite one, is done.
        let mut run = 1usize;
        let down = before(&self[1], &self[0]);

        while run < n && before(&self[run], &self[run - 1]) == down {
            run += 1;
        }

        if run == n {
            if down {
                self.reverse();
            }

            return;
        }

        quick(self as *mut T, n, &before, 2 * n.ilog2(), false);
    }

    pub fn is_sorted(&self) -> bool {
        for i in 1..self.len() {
            if self[i] < self[i - 1] {
                return false;
            }
        }

        true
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
