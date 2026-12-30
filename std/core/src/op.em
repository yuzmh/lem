// What the operators call. With `open`, an impl can have other types than these.

#[op(add)]
#[open]
pub trait Add {
    fn add(self, other: Self) -> Self;
}

#[op(sub)]
#[open]
pub trait Sub {
    fn sub(self, other: Self) -> Self;
}

#[op(mul)]
#[open]
pub trait Mul {
    fn mul(self, other: Self) -> Self;
}

#[op(div)]
#[open]
pub trait Div {
    fn div(self, other: Self) -> Self;
}

#[op(rem)]
#[open]
pub trait Rem {
    fn rem(self, other: Self) -> Self;
}

#[op(and)]
#[open]
pub trait And {
    fn and(self, other: Self) -> Self;
}

#[op(or)]
#[open]
pub trait Or {
    fn or(self, other: Self) -> Self;
}

#[op(xor)]
#[open]
pub trait Xor {
    fn xor(self, other: Self) -> Self;
}

#[op(shl)]
#[open]
pub trait Shl {
    fn shl(self, other: Self) -> Self;
}

#[op(shr)]
#[open]
pub trait Shr {
    fn shr(self, other: Self) -> Self;
}

#[op(neg)]
#[open]
pub trait Neg {
    fn neg(self) -> Self;
}

#[op(not)]
#[open]
pub trait Not {
    fn not(self) -> Self;
}

// `a += b` and so on. Without an impl, it is `a = a + b`.
#[op(add_assign)]
#[open]
pub trait AddAssign {
    fn add_assign(&mut self, other: Self);
}

#[op(sub_assign)]
#[open]
pub trait SubAssign {
    fn sub_assign(&mut self, other: Self);
}

#[op(mul_assign)]
#[open]
pub trait MulAssign {
    fn mul_assign(&mut self, other: Self);
}

#[op(div_assign)]
#[open]
pub trait DivAssign {
    fn div_assign(&mut self, other: Self);
}

#[op(rem_assign)]
#[open]
pub trait RemAssign {
    fn rem_assign(&mut self, other: Self);
}

#[op(and_assign)]
#[open]
pub trait AndAssign {
    fn and_assign(&mut self, other: Self);
}

#[op(or_assign)]
#[open]
pub trait OrAssign {
    fn or_assign(&mut self, other: Self);
}

#[op(xor_assign)]
#[open]
pub trait XorAssign {
    fn xor_assign(&mut self, other: Self);
}

#[op(shl_assign)]
#[open]
pub trait ShlAssign {
    fn shl_assign(&mut self, other: Self);
}

#[op(shr_assign)]
#[open]
pub trait ShrAssign {
    fn shr_assign(&mut self, other: Self);
}

// `*x`, and a change of it. Fields, functions and loops look behind it, too.
#[op(deref)]
#[open]
pub trait Deref {
    fn deref(&self) -> &Self;
}

#[op(deref_mut)]
#[open]
pub trait DerefMut {
    fn deref_mut(&mut self) -> &mut Self;
}

// `a[i]`, and a change of it.
#[op(index)]
#[open]
pub trait Index {
    fn index(&self, at: usize) -> &Self;
}

#[op(index_mut)]
#[open]
pub trait IndexMut {
    fn indexmut(&mut self, at: usize) -> &mut Self;
}

// The values of a loop, one after another, up to the first `None`.
#[op(next)]
#[open]
pub trait Iter {
    fn next(&mut self) -> Option<Self>;
}
