//! Traits with parameters, types, constants, and traits that they need.

use alloc::vec::Vec;

trait Area {
    const SIDES: u32;
    const NAME: &str = "shape";

    fn area(&self) -> u32;

    fn all(&self) -> u32 {
        self.area() * Self::SIDES
    }
}

struct Square(u32);

struct Triangle {
    b: u32,
    h: u32,
}

impl Area for Square {
    const SIDES: u32 = 4;

    fn area(&self) -> u32 {
        self.0 * self.0
    }
}

impl Area for Triangle {
    const SIDES: u32 = 3;
    const NAME: &str = "triangle";

    fn area(&self) -> u32 {
        self.b * self.h / 2
    }
}

impl Square {
    const UNIT: Square = Square(1);
    const LEN: usize = 3;
    const FIBS: [u32; 5] = {
        let mut a = [1u32; 5];

        for i in 2..5 {
            a[i] = a[i - 1] + a[i - 2];
        }

        a
    };

    fn sevens() -> [u8; Self::LEN] {
        [7; Self::LEN]
    }
}

fn sides<T: Area>(x: &T) -> u32 {
    let all = [0u8; T::SIDES as usize];

    all.len() as u32 + T::SIDES
}

fn which(x: usize) -> u32 {
    match x {
        Square::LEN => 1,
        _ => 0,
    }
}

#[test]
fn constants() {
    assert!(Square(3).all() == 36 && Triangle { b: 2, h: 3 }.all() == 9);
    assert!(sides(&Square(1)) == 8 && sides(&Triangle { b: 1, h: 1 }) == 6);
    assert!(Square::UNIT.0 == 1 && Square::sevens()[2] == 7 && Square::FIBS[4] == 5);
    assert!(Square::NAME == "shape" && Triangle::NAME == "triangle");
    assert!(which(3) == 1 && which(4) == 0);
}

trait Named {
    fn name(&self) -> u32;
}

trait Loud: Named {
    fn loud(&self) -> u32 {
        self.name() * 10
    }
}

impl Named for Square {
    fn name(&self) -> u32 {
        self.0
    }
}

impl Loud for Square {}

fn shout<T: Loud>(x: &T) -> u32 {
    x.loud() + x.name()
}

fn shout_any(x: &dyn Loud) -> u32 {
    x.loud() + x.name()
}

#[test]
fn needs() {
    assert!(shout(&Square(2)) == 22 && shout_any(&Square(2)) == 22);
}

trait Steps {
    type Item;

    fn step(&mut self) -> Option<Self::Item>;

    fn count(&mut self) -> u32 {
        let mut n = 0u32;

        while let Some(_) = self.step() {
            n += 1;
        }

        n
    }
}

struct Down(u32);

impl Steps for Down {
    type Item = u32;

    fn step(&mut self) -> Option<u32> {
        if self.0 == 0 {
            return None;
        }

        self.0 -= 1;
        Some(self.0)
    }
}

struct Each<T> {
    all: Vec<T>,
}

impl Steps for Each<T> {
    type Item = T;

    fn step(&mut self) -> Option<T> {
        self.all.pop()
    }
}

fn sum<S: Steps<Item = u32>>(mut s: S) -> u32 {
    let mut all = 0u32;

    while let Some(x) = s.step() {
        all += x;
    }

    all
}

fn collect<S: Steps>(mut s: S) -> Vec<S::Item> {
    let mut all = Vec::<S::Item>::new();

    while let Some(x) = s.step() {
        all.push(x);
    }

    all
}

fn first<S, T>(mut s: S) -> Option<T>
where
    S: Steps<Item = T>,
    T: Copy,
{
    s.step()
}

#[test]
fn types() {
    assert!(sum(Down(4)) == 6 && Down(5).count() == 5 && first(Down(3)) == Some(2));

    let mut v = Vec::<u8>::new();

    v.push(1);
    v.push(2);

    let c = collect(Each { all: v });

    assert!(c.len() == 2 && c[0] == 2);
}

trait To<T> {
    fn to(&self) -> T;

    fn again(&self) -> T {
        self.to()
    }
}

impl To<u8> for Square {
    fn to(&self) -> u8 {
        self.0 as u8
    }
}

impl To<bool> for Square {
    fn to(&self) -> bool {
        self.0 > 0
    }
}

impl From<u32> for Triangle {
    fn from(x: u32) -> Self {
        Self { b: x, h: 1 }
    }
}

impl From<bool> for Triangle {
    fn from(x: bool) -> Self {
        Self { b: 0, h: 0 }
    }
}

impl From<(u32, u32)> for Triangle {
    fn from(x: (u32, u32)) -> Self {
        Self { b: x.0, h: x.1 }
    }
}

trait Plus<R> {
    type Out;

    fn plus(&self, other: R) -> Self::Out;
}

impl Plus<u32> for u32 {
    type Out = u64;

    fn plus(&self, other: u32) -> u64 {
        *self as u64 + other as u64
    }
}

impl Plus<&str> for u32 {
    type Out = usize;

    fn plus(&self, other: &str) -> usize {
        other.len() + *self as usize
    }
}

fn byte<T: To<u8>>(x: &T) -> u32 {
    let y = x.to();

    y as u32 + 1
}

fn byte_of(x: &dyn To<u8>) -> u8 {
    x.to() + x.again()
}

#[test]
fn parameters() {
    let x: u8 = Square(9).to();
    let y: bool = Square(9).again();

    assert!(x == 9 && y && byte(&Square(4)) == 5 && byte_of(&Square(4)) == 8);
    assert!(Triangle::from(5u32).b == 5 && Triangle::from(6).b == 6);
    assert!(Triangle::from(true).b == 0 && Triangle::from((3u32, 4u32)).h == 4);
    assert!(1u32.plus(2u32) == 3u64 && 1u32.plus("abc") == 4usize);
}

struct Boxed<T> {
    x: T,
}

impl Named for Boxed<T>
where
    T: Named,
{
    fn name(&self) -> u32 {
        self.x.name() + 1
    }
}

fn name<T: Named>(x: &T) -> u32 {
    x.name()
}

#[test]
fn conditions() {
    assert!(name(&Boxed { x: Boxed { x: Square(5) } }) == 7);
}

struct Small(u8);

enum Wrong {
    Small(u8),
    Other,
}

impl From<Small> for Wrong {
    fn from(x: Small) -> Self {
        Wrong::Small(x.0)
    }
}

fn small(x: u8) -> Result<u32, Small> {
    if x < 10 { Err(Small(x)) } else { Ok(x as u32) }
}

fn large(x: u8) -> Result<u32, Wrong> {
    let n = small(x)?;

    if n > 100 { Err(Other) } else { Ok(n + 1) }
}

#[test]
fn errors() {
    assert!(matches!(large(5), Err(Small(5))) && matches!(large(200), Err(Other)));
    assert!(matches!(large(50), Ok(51)));
}

struct Words {
    all: Vec<Vec<u8>>,
    n: usize,
}

impl Iter<Vec<u8>> for Words {
    fn next(&mut self) -> Option<Vec<u8>> {
        self.n += 1;
        self.all.pop()
    }
}

#[test]
fn values() {
    let mut w = Words { all: Vec::new(), n: 0 };
    let mut n = 0;

    w.all.push(Vec::new());
    w.all.push(Vec::new());
    w.all[1].push(4u8);

    for v in w {
        n += v.len() + 10;
    }

    assert!(n == 21);
}

fn whole<G: Iter<u64>>(all: G) -> u64 {
    let mut sum = 0;

    for x in all {
        sum += x;
    }

    sum
}

// The bound tells the type of the numbers.
#[test]
fn ranges() {
    assert!(whole(0..5) == 10 && whole(0..5_000_000_000 - 4_999_999_999) == 0);
}

trait Size {
    fn size(&self) -> u32;
}

impl Size for u32 {
    fn size(&self) -> u32 {
        *self
    }
}

impl Size for str {
    fn size(&self) -> u32 {
        self.len() as u32
    }
}

fn sizes(a: impl Size, b: &impl Size, f: impl fn(u32) -> u32) -> u32 {
    f(a.size()) + b.size()
}

// Its own names come first, and are the only ones to write.
fn last<T: Copy>(first: T, all: impl Iter<T>) -> T {
    let mut x = first;

    for y in all {
        x = y;
    }

    x
}

#[test]
fn any_type_with_a_trait() {
    same!(sizes(2u32, "four", |x| x * 10), 24);
    same!(last::<u8>(0, 1..=4), 4);
}
