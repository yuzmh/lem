// Impls for one choice of what stands in the `<>` of a type.

use alloc::Str;
use alloc::Vec;

struct Pair<A, B> {
    a: A,
    b: B,
}

struct Mark {
    n: u32,
}

type Byte = u8;

impl Pair<A, B> {
    fn both(a: A, b: B) -> Self {
        Self { a, b }
    }

    fn kind(&self) -> u32 {
        0
    }
}

impl Pair<Byte, u8> {
    fn sum(&self) -> u32 {
        self.a as u32 + self.b as u32
    }

    fn ones() -> Self {
        Self { a: 1, b: 1 }
    }
}

impl Pair<Mark, u16> {
    fn sum(&self) -> u32 {
        self.a.n + self.b as u32
    }

    fn marked(n: u32) -> Self {
        Self { a: Mark { n }, b: 1 }
    }
}

// Only the first one is chosen here.
impl Pair<Vec<u8>, B> {
    fn sum(&self) -> u32 {
        self.a.len() as u32
    }

    const LIMIT: u32 = 77;
}

trait Name {
    const LONG: bool = false;

    fn name(&self) -> u32;

    fn twice(&self) -> u32 {
        self.name() * 2
    }
}

impl Name for Pair<u8, u8> {
    fn name(&self) -> u32 {
        8
    }
}

impl Name for Pair<u16, B> {
    const LONG: bool = true;

    fn name(&self) -> u32 {
        16
    }
}

impl Name for Pair<&str, B> {
    fn name(&self) -> u32 {
        self.a.len() as u32
    }
}

impl From<u8> for Pair<u8, u8> {
    fn from(x: u8) -> Self {
        Self { a: x, b: x }
    }
}

impl From<u8> for Pair<u16, u16> {
    fn from(x: u8) -> Self {
        Self { a: x as u16 * 256, b: 0 }
    }
}

struct Buf<N: usize> {
    all: [u8; N],
}

impl Buf<4> {
    fn word(&self) -> u32 {
        self.all[0] as u32 + self.all[3] as u32
    }
}

impl Buf<{ 1 + 1 }> {
    fn word(&self) -> u32 {
        self.all[1] as u32
    }
}

trait Size {
    fn size(&self) -> u32;
}

impl Size for [u8] {
    fn size(&self) -> u32 {
        1
    }
}

impl Size for [T; 3] {
    fn size(&self) -> u32 {
        3
    }
}

impl Size for (u8, T) {
    fn size(&self) -> u32 {
        2
    }
}

fn named<T: Name>(x: &T) -> u32 {
    x.name() + x.twice()
}

#[test]
fn functions() {
    let bytes = Pair::both(3u8, 4u8);

    assert!(bytes.sum() == 7 && bytes.kind() == 0);
    assert!(Pair::ones().sum() == 2 && Pair::<Mark, u16>::marked(5).sum() == 6);
    assert!(Pair::marked(6).sum() == 7);

    let mut all = Vec::new();

    all.push(1u8);
    all.push(2);
    assert!(Pair::both(all, Str::from("x")).sum() == 2);
    assert!(Pair::<Vec<u8>, bool>::LIMIT == 77);
}

#[test]
fn traits() {
    let short = Pair::both(1u8, 2u8);
    let object: &dyn Name = &short;

    assert!(named(&short) == 24 && object.name() == 8 && object.twice() == 16);
    assert!(named(&Pair::both(1u16, "x")) == 48 && named(&Pair::both("abc", ())) == 9);
    assert!(Pair::<u16, u8>::LONG && !Pair::<u8, u8>::LONG);
}

#[test]
fn values() {
    let small: Pair<u8, u8> = Pair::from(3);
    let large: Pair<u16, u16> = Pair::from(3);

    assert!(small.a == 3 && large.a == 768);

    let make: fn(u8) -> Pair<u16, u16> = Pair::from;

    assert!(make(1).a == 256);
}

#[test]
fn numbers() {
    assert!(Buf { all: [1, 2, 3, 4] }.word() == 5 && Buf { all: [1, 2] }.word() == 2);
}

#[test]
fn others() {
    assert!([1u8, 2].size() == 1 && [1u16, 2, 3].size() == 3 && (1u8, "x").size() == 2);
}
