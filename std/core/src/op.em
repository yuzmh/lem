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
#[op(next)]
#[open]
pub trait Iter {
    fn next(&mut self) -> Option<Self>;
}
