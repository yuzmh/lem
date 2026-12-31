// What the operators call. With `#[open]`, an impl can have other types than these.

// A trait for `a + b` and one for `a += b`, which without an impl is `a = a + b`.
macro operators(all: [Expr]) -> Items {
    let mut out: Items = quote {};

    for i in 0..all.len() / 6 {
        let op = all[6 * i];
        let name = all[6 * i + 1];
        let f = all[6 * i + 2];
        let op_assign = all[6 * i + 3];
        let name_assign = all[6 * i + 4];
        let f_assign = all[6 * i + 5];

        out = out
            + quote {
                #[op($op)]
                #[open]
                pub trait $name {
                    fn $f(self, other: Self) -> Self;
                }

                #[op($op_assign)]
                #[open]
                pub trait $name_assign {
                    fn $f_assign(&mut self, other: Self);
                }
            };
    }

    out
}

operators!(
    add, Add, add, add_assign, AddAssign, add_assign,
    sub, Sub, sub, sub_assign, SubAssign, sub_assign,
    mul, Mul, mul, mul_assign, MulAssign, mul_assign,
    div, Div, div, div_assign, DivAssign, div_assign,
    rem, Rem, rem, rem_assign, RemAssign, rem_assign,
    and, And, and, and_assign, AndAssign, and_assign,
    or, Or, or, or_assign, OrAssign, or_assign,
    xor, Xor, xor, xor_assign, XorAssign, xor_assign,
    shl, Shl, shl, shl_assign, ShlAssign, shl_assign,
    shr, Shr, shr, shr_assign, ShrAssign, shr_assign
);

// What `?` calls if the function returns another type of errors.
#[op(from)]
pub trait From<T> {
    fn from(x: T) -> Self;
}

// `-a`
#[op(neg)]
#[open]
pub trait Neg {
    fn neg(self) -> Self;
}

// `!a`
#[op(not)]
#[open]
pub trait Not {
    fn not(self) -> Self;
}

// `a[i]`
#[op(index)]
#[open]
pub trait Index {
    fn index(&self, at: usize) -> &Self;
}

// A change of `a[i]`.
#[op(index_mut)]
#[open]
pub trait IndexMut {
    fn index_mut(&mut self, at: usize) -> &mut Self;
}

// `*x`. Fields, functions and loops look behind it, too.
#[op(deref)]
#[open]
pub trait Deref {
    fn deref(&self) -> &Self;
}

// A change of `*x`.
#[op(deref_mut)]
#[open]
pub trait DerefMut {
    fn deref_mut(&mut self) -> &mut Self;
}

// The values of a `for`, one after another, up to the first `None`.
//
// What returns a generator computes nothing before somebody asks, and takes no memory.
#[op(next)]
pub trait Iter<T> {
    fn next(&mut self) -> Option<T>;

    fn map<U, F: fn(T) -> U>(self, f: F) -> impl Iter<U> {
        for x in self {
            yield f(x);
        }
    }

    // The values that `fits` is true for.
    fn filter<F: fn(&T) -> bool>(self, fits: F) -> impl Iter<T> {
        for x in self {
            if fits(&x) {
                yield x;
            }
        }
    }

    // The values up to the first one that `fits` is false for.
    fn until<F: fn(&T) -> bool>(self, stop: F) -> impl Iter<T> {
        for x in self {
            if stop(&x) {
                return;
            }

            yield x;
        }
    }

    // The first `n` values.
    fn take(self, n: usize) -> impl Iter<T> {
        let mut all = self;

        for _ in 0..n {
            match all.next() {
                Some(x) => yield x,
                None => return,
            }
        }
    }

    // All but the first `n` values.
    fn skip(self, n: usize) -> impl Iter<T> {
        let mut left = n;

        for x in self {
            if left > 0 {
                left -= 1;
            } else {
                yield x;
            }
        }
    }

    // Each value behind its number, from 0 on.
    fn index(self) -> impl Iter<(usize, T)> {
        let mut n = 0usize;

        for x in self {
            yield (n, x);
            n += 1;
        }
    }

    // The values of two, as long as both have one.
    fn zip<U, G: Iter<U>>(self, other: G) -> impl Iter<(T, U)> {
        let mut others = values(other);

        for x in self {
            match others.next() {
                Some(y) => yield (x, y),
                None => return,
            }
        }
    }

    // The values of this, and then those of `other`.
    fn chain<G: Iter<T>>(self, other: G) -> impl Iter<T> {
        yield each self;
        yield each other;
    }

    // Combines all values with what was combined before, beginning with `first`.
    fn fold<A, F: fn(A, T) -> A>(self, first: A, f: F) -> A {
        let mut so = first;

        for x in self {
            so = f(so, x);
        }

        so
    }

    fn sum(self) -> T {
        let mut total = T::default();

        for x in self {
            total += x;
        }

        total
    }

    // How many there are.
    fn count(self) -> usize {
        let mut n = 0usize;

        for _ in self {
            n += 1;
        }

        n
    }

    // Stops at the first value that fits.
    fn any<F: fn(T) -> bool>(self, fits: F) -> bool {
        for x in self {
            if fits(x) {
                return true;
            }
        }

        false
    }

    // Stops at the first value that does not fit.
    fn all<F: fn(T) -> bool>(self, fits: F) -> bool {
        for x in self {
            if !fits(x) {
                return false;
            }
        }

        true
    }
}

// The values of what `for` can take, such as a borrowed list.
fn values<T, G: Iter<T>>(all: G) -> impl Iter<T> {
    yield each all;
}

// What a function gives that has a `yield`.
impl Iter<T> for gen<T> {
    fn next(&mut self) -> Option<T> {
        self.next()
    }
}
