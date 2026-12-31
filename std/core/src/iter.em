// What works on all that `for` can go through: generators, ranges, slices and types with `Iter`.
// What returns a generator computes nothing before somebody asks, and takes no memory.

pub fn map<G: Iter<T>, T, U, F: fn(T) -> U>(all: G, f: F) -> impl Iter<U> {
    for x in all {
        yield f(x);
    }
}

pub fn filter<G: Iter<T>, T, F: fn(&T) -> bool>(all: G, keep: F) -> impl Iter<T> {
    for x in all {
        if keep(&x) {
            yield x;
        }
    }
}

// Combines all values with what was combined before, beginning with `first`.
pub fn fold<G: Iter<T>, A, T, F: fn(A, T) -> A>(all: G, first: A, f: F) -> A {
    let mut so = first;

    for x in all {
        so = f(so, x);
    }

    so
}

pub fn sum<G: Iter<T>, T: Default>(all: G) -> T {
    let mut total = T::default();

    for x in all {
        total += x;
    }

    total
}

pub fn count<G>(all: G) -> usize {
    let mut n = 0usize;

    for _ in all {
        n += 1;
    }

    n
}

// Stops at the first value that fits.
pub fn any<G: Iter<T>, T, F: fn(T) -> bool>(all: G, fits: F) -> bool {
    for x in all {
        if fits(x) {
            return true;
        }
    }

    false
}

// Stops at the first value that does not fit.
pub fn all<G: Iter<T>, T, F: fn(T) -> bool>(values: G, fits: F) -> bool {
    for x in values {
        if !fits(x) {
            return false;
        }
    }

    true
}
