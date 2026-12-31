// A set of small numbers, one bit for each.

use core::fmt::{listed, Write};

#[derive(Clone)]
pub struct Bits {
    all: Vec<u64>,
}

impl Bits {
    pub const fn new() -> Self {
        Self { all: Vec::new() }
    }

    // An empty set with room for the numbers below `n`.
    pub fn with(n: usize) -> Self {
        Self { all: Vec::with(n.div_up(64)) }
    }

    pub fn has(&self, n: usize) -> bool {
        n / 64 < self.all.len() && self.all[n / 64] >> (n % 64) as u32 & 1 != 0
    }

    // Adds `n`, and returns whether it is new.
    pub fn add(&mut self, n: usize) -> bool {
        if n / 64 >= self.all.len() {
            self.all.resize(n / 64 + 1, 0);
        }

        let new = !self.has(n);

        self.all[n / 64] |= 1u64 << (n % 64) as u32;
        new
    }

    // Takes `n` out, and returns whether it was there.
    pub fn remove(&mut self, n: usize) -> bool {
        if !self.has(n) {
            return false;
        }

        self.all[n / 64] &= !(1u64 << (n % 64) as u32);
        true
    }

    pub fn clear(&mut self) {
        self.all.clear();
    }

    // How many numbers are in it.
    pub fn len(&self) -> usize {
        let mut n = 0usize;

        for x in &self.all {
            n += x.popcnt() as usize;
        }

        n
    }

    pub fn empty(&self) -> bool {
        !self.all.iter().any(|x| *x != 0)
    }

    // The numbers, from the smallest on.
    pub fn iter(&self) -> impl Iter<usize> {
        for i in 0..self.all.len() {
            let mut x = self.all[i];

            while x != 0 {
                yield i * 64 + x.ctz() as usize;
                x &= x - 1;
            }
        }
    }
}

impl Default for Bits {
    fn default() -> Self {
        Self::new()
    }
}

impl Equal for Bits {
    fn equal(&self, other: &Self) -> bool {
        let n = self.all.len().max(other.all.len());

        for i in 0..n {
            if self.all.get(i).map(|x| *x).or(0) != other.all.get(i).map(|x| *x).or(0) {
                return false;
            }
        }

        true
    }
}

impl Debug for Bits {
    fn debug<W: Write>(&self, to: &mut W) {
        listed(to, "{", self.iter(), "}");
    }
}
