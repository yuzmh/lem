// What works on all that `for` can go through: generators, ranges, slices and types with `Iter`.

pub fn map<G: gen<T>, T, U, F: fn(T) -> U>(all: G, f: F) -> gen<U> {
    for x in all {
        yield f(x);
    }
}

pub fn filter<G: gen<T>, T, F: fn(&T) -> bool>(all: G, keep: F) -> gen<T> {
    for x in all {
        if keep(&x) {
            yield x;
        }
    }
}

// Combines all values with what was combined before, beginning with `first`.
pub fn fold<G: gen<T>, A, T, F: fn(A, T) -> A>(all: G, first: A, f: F) -> A {
    let mut so = first;

    for x in all {
        so = f(so, x);
    }

    so
}

pub fn sum<G: gen<T>, T: Default>(all: G) -> T {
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
pub fn any<G: gen<T>, T, F: fn(T) -> bool>(all: G, fits: F) -> bool {
    for x in all {
        if fits(x) {
            return true;
        }
    }

    false
}

// Stops at the first value that does not fit.
pub fn all<G: gen<T>, T, F: fn(T) -> bool>(values: G, fits: F) -> bool {
    for x in values {
        if !fits(x) {
            return false;
        }
    }

    true
}

// Fills `to` from the start, and returns how many values it took. It stops when `to` is full.
pub fn collect<G: gen<T>, T>(all: G, to: &mut [T]) -> usize {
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

// Each value with its number, beginning with 0.
pub fn number<G: gen<T>, T>(all: G) -> gen<(usize, T)> {
    let mut i = 0usize;

    for x in all {
        yield (i, x);
        i += 1;
    }
}

// The first `n` values.
pub fn take<G: gen<T>, T>(all: G, n: usize) -> gen<T> {
    let mut left = n;

    if left == 0 {
        return;
    }

    for x in all {
        yield x;
        left -= 1;

        if left == 0 {
            return;
        }
    }
}

// All values behind the first `n`.
pub fn skip<G: gen<T>, T>(all: G, n: usize) -> gen<T> {
    let mut left = n;

    for x in all {
        if left == 0 {
            yield x;
        } else {
            left -= 1;
        }
    }
}

// The values of both, first those of `a`.
pub fn chain<G: gen<T>, H: gen<T>, T>(a: G, b: H) -> gen<T> {
    for x in a {
        yield x;
    }

    for x in b {
        yield x;
    }
}
