/// What `a..b` is as a value: the integers from `start` to the one before `end`.
#[range]
#[derive(Copy, Equal, Debug)]
pub struct Range<T> {
    pub start: T,
    pub end: T,
}

impl Range<T> {
    #[inline]
    pub const fn len(&self) -> usize {
        if self.start < self.end {
            self.end as usize -% self.start as usize
        } else {
            0
        }
    }

    #[inline]
    pub const fn empty(&self) -> bool {
        self.start >= self.end
    }

    #[inline]
    pub const fn has(&self, x: T) -> bool {
        self.start <= x && x < self.end
    }
}

impl Iter<T> for Range<T> {
    #[inline]
    fn next(&mut self) -> Option<T> {
        if self.start >= self.end {
            return None;
        }

        let x = self.start;

        self.start = x + 1;
        Some(x)
    }
}
