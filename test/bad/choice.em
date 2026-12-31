// Impls for one choice of a type that overlap, or that do not fit.

struct Pair<A, B> {
    a: A,
    b: B,
}

struct Only<T: Copy> {
    x: T,
}

struct Buf<N: usize> {
    all: [u8; N],
}

trait Show {
    fn show(&self) -> u32;
}

impl Pair<A, B> {
    fn sum(&self) -> u32 {
        0
    }
}

impl Pair<u8, u8> {
    fn sum(&self) -> u32 { //! the type already has a function `sum`
        1
    }
}

impl Pair<u16, B> {
    fn half(&self) -> u32 {
        1
    }
}

impl Pair<A, u16> {
    fn half(&self) -> u32 { //! the type already has a function `half`
        1
    }
}

impl Show for Pair<u8, B> {
    fn show(&self) -> u32 {
        1
    }
}

impl Show for Pair<A, u8> { //! the type already has an impl of this trait
    fn show(&self) -> u32 {
        2
    }
}

impl Drop for Only<u8> { //! `drop` is for all types in <>
    fn drop(&mut self) {}
}

impl Buf<u8> {} //! there is no `u8` here

fn uses(a: Pair<u32, u32>, b: Pair<u8, u16>) {
    a.sum();
    a.half(); //! has no function `half`
    b.show();
}

fn trait_only(a: Pair<u32, u32>) {
    a.show(); //! has no function `show`
}

impl Pair<i8, i8> {
    fn made() -> Self {
        Self { a: 1, b: 1 }
    }
}

impl Pair<i16, i16> {
    fn made() -> Self {
        Self { a: 1, b: 1 }
    }
}

fn unclear() {
    let x = Pair::made(); //! nothing tells which `made`
}

fn told() {
    let x: Pair<i8, i8> = Pair::made();
}
