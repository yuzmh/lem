// A set of values: a `Map` without values.

use core::fmt::{listed, Write};

#[derive(Clone)]
pub struct Set<T> {
    all: Map<T, ()>,
}

impl Set<T> {
    // An empty set, which needs no memory yet.
    pub const fn new() -> Self {
        Self { all: Map::new() }
    }

    // An empty set with room for `n` values.
    pub fn with(n: usize) -> Self {
        Self { all: Map::with(n) }
    }

    // All values of a generator, or of what else `for` can go through.
    pub fn from<G: Iter<T>>(all: G) -> Self {
        let mut set = Self::new();

        for x in all {
            set.add(x);
        }

        set
    }

    pub const fn len(&self) -> usize {
        self.all.len()
    }

    pub const fn empty(&self) -> bool {
        self.all.empty()
    }

    pub fn reserve(&mut self, more: usize) {
        self.all.reserve(more);
    }

    // Adds `x`, and returns whether it is new. A value that is there stays.
    pub fn add(&mut self, x: T) -> bool {
        let before = self.all.len();

        self.all.or_put(x, ());
        self.all.len() > before
    }

    pub fn has<Q: Hash + Equal>(&self, x: &Q) -> bool {
        self.all.has(x)
    }

    // Takes `x` out, and returns whether it was there.
    pub fn remove<Q: Hash + Equal>(&mut self, x: &Q) -> bool {
        self.all.remove(x).some()
    }

    pub fn clear(&mut self) {
        self.all.clear();
    }

    // The values that are in this set or in the other one, each once.
    pub fn union(&self, other: &Self) -> impl Iter<&T> {
        for x in self.iter() {
            yield x;
        }

        for x in other.iter() {
            if !self.has::<T>(x) {
                yield x;
            }
        }
    }

    // Those that are in both.
    pub fn inter(&self, other: &Self) -> impl Iter<&T> {
        for x in self.iter() {
            if other.has::<T>(x) {
                yield x;
            }
        }
    }

    // Those that are in this set and not in the other one.
    pub fn diff(&self, other: &Self) -> impl Iter<&T> {
        for x in self.iter() {
            if !other.has::<T>(x) {
                yield x;
            }
        }
    }

    // Whether the other set has all values of this one.
    pub fn subset(&self, other: &Self) -> bool {
        for x in self.iter() {
            if !other.has::<T>(x) {
                return false;
            }
        }

        true
    }

    // The values, in no order.
    pub fn iter(&self) -> impl Iter<&T> {
        self.all.keys()
    }
}

impl Default for Set<T> {
    fn default() -> Self {
        Self::new()
    }
}

impl Equal for Set<T> {
    fn equal(&self, other: &Self) -> bool {
        self.len() == other.len() && self.subset(other)
    }
}

impl Debug for Set<T> {
    fn debug<W: Write>(&self, to: &mut W) {
        listed(to, "{", self.iter(), "}");
    }
}
