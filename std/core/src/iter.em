// What works on all that `for` can go through: generators, ranges and types with `Iter`. The
// types of the values follow from the closures.

pub fn map<G, T, U, F: fn(T) -> U>(all: G, f: F) -> gen<U> {
    for x in all {
        yield f(x);
    }
}

pub fn filter<G, T: Copy, F: fn(T) -> bool>(all: G, keep: F) -> gen<T> {
    for x in all {
        if keep(x) {
            yield x;
        }
    }
}

// Combines all values with what was combined before, beginning with `first`.
pub fn fold<G, A, T, F: fn(A, T) -> A>(all: G, first: A, f: F) -> A {
    let mut so = first;

    for x in all {
        so = f(so, x);
    }

    so
}

pub fn sum<G, T: Default>(all: G) -> T {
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
pub fn any<G, T, F: fn(T) -> bool>(all: G, fits: F) -> bool {
    for x in all {
        if fits(x) {
            return true;
        }
    }

    false
}

// Stops at the first value that does not fit.
pub fn all<G, T, F: fn(T) -> bool>(values: G, fits: F) -> bool {
    for x in values {
        if !fits(x) {
            return false;
        }
    }

    true
}

// Fills `to` from the start, and returns how many values it took. It stops when `to` is full.
pub fn collect<G, T: Copy>(all: G, to: &mut [T]) -> usize {
    let mut n = 0usize;

    if to.len() == 0 {
        return 0;
    }

    for x in all {
        to[n] = x;
        n += 1;

        if n == to.len() {
            break;
        }
    }

    n
}
