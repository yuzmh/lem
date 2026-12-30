// What the operators call. With `open`, an impl can have other types than these.

#[op("+")]
#[open]
pub trait Add {
    fn add(self, other: Self) -> Self;
}

#[op("-")]
#[open]
pub trait Sub {
    fn sub(self, other: Self) -> Self;
}

#[op("*")]
#[open]
pub trait Mul {
    fn mul(self, other: Self) -> Self;
}

#[op("/")]
#[open]
pub trait Div {
    fn div(self, other: Self) -> Self;
}

#[op("%")]
#[open]
pub trait Rem {
    fn rem(self, other: Self) -> Self;
}

#[op("&")]
#[open]
pub trait And {
    fn and(self, other: Self) -> Self;
}

#[op("|")]
#[open]
pub trait Or {
    fn or(self, other: Self) -> Self;
}

#[op("^")]
#[open]
pub trait Xor {
    fn xor(self, other: Self) -> Self;
}

#[op("<<")]
#[open]
pub trait Shl {
    fn shl(self, other: Self) -> Self;
}

#[op(">>")]
#[open]
pub trait Shr {
    fn shr(self, other: Self) -> Self;
}

#[op("-x")]
#[open]
pub trait Neg {
    fn neg(self) -> Self;
}

#[op("!x")]
#[open]
pub trait Not {
    fn not(self) -> Self;
}

// `a[i]`, and a change of it.
#[op("a[i]")]
#[open]
pub trait Index {
    fn index(&self, at: usize) -> &Self;
}

#[op("a[i] =")]
#[open]
pub trait IndexMut {
    fn indexmut(&mut self, at: usize) -> &mut Self;
}

// The values of a loop, one after another, up to the first `None`.
#[op("for")]
#[open]
pub trait Iter {
    fn next(&mut self) -> Option<Self>;
}
