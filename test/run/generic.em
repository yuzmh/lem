// Types and values in <>, traits, refinements, contracts, constants and macros.

trait Area {
    fn area(&self) -> u32;

    fn twice(&self) -> u32 {
        self.area() * 2
    }
}

struct Square { side: u32 }

struct Rect { w: u32, h: u32 }

impl Area for Square {
    fn area(&self) -> u32 { self.side * self.side }
}

impl Area for Rect {
    fn area(&self) -> u32 { self.w * self.h }

    fn twice(&self) -> u32 { 1 }
}

impl Area for u32 {
    fn area(&self) -> u32 { *self }
}

fn total<A: Area, B: Area>(a: &A, b: &B) -> u32 {
    a.area() + b.twice()
}

fn max<T: Copy>(a: T, b: T) -> T {
    if a > b { a } else { b }
}

struct Grid<T, W: usize, H: usize> {
    cells: [[T; W]; H],
}

type Below<N: usize> = usize where self < N;
type Percent = u8 where self <= 100;

impl Grid<T, W, H> {
    #[no_panic]
    fn at(&self, x: Below<W>, y: Below<H>) -> &T {
        &self.cells[y][x]
    }

    const fn size() -> usize { W * H }
}

const fn power(base: u64, n: u32) -> u64 {
    let mut result = 1;

    for i in 0..n {
        result *= base;
    }

    result
}

const BIG: u64 = power(3, 20);
const TABLE: [u8; 4] = squares();
const NAME: &str = "lem";
static PRIMES: [u32; 5] = [2, 3, 5, 7, 11];

const fn squares() -> [u8; 4] {
    let mut a = [0u8; 4];

    for i in 0..4 {
        a[i] = (i * i) as u8;
    }

    a
}

macro square(x: Expr) -> Expr {
    quote {
        {
            let v = $x;
            v * v
        }
    }
}

macro unless(cond: Expr, value: Expr, other: Expr) -> Expr {
    quote { if $cond { $other } else { $value } }
}

macro power4(x: Expr) -> Expr {
    let two = quote { square!($x) };

    quote { square!($two) }
}

macro repeat3(x: Expr) -> Expr {
    let mut all = quote { 0 };

    for i in 0..3 {
        all = quote { $all + $x };
    }

    all
}

#[test]
fn traits() {
    assert!(total(&Square { side: 3 }, &Rect { w: 1, h: 2 }) == 10);
    assert!(total(&Rect { w: 4, h: 2 }, &Square { side: 3 }) == 26);
    assert!(total(&5u32, &6u32) == 17);
}

#[test]
fn values() {
    assert!(max(3, 9) == 9);
    assert!(max(2.5, 1.5) == 2.5);
    assert!(max::<u8>(1, 2) == 2);

    let g = Grid::<u8, 3, 2> { cells: [[1, 2, 3], [4, 5, 6]] };

    assert!(*g.at(2, 1) == 6);
    assert!(Grid::<u8, 3, 2>::size() == 6);
    assert!(size_of::<Grid<u16, 5, 5>>() == 50);
}

#[noinline]
fn some(n: u8) -> u8 { n }

#[test]
fn refined() {
    let p: Percent = 40;
    let q = p + 10;

    assert!(q == 50);
}

#[test(panic)]
fn unrefined() {
    let p: Percent = some(101);
}

#[pre(b != 0)]
#[post(result <= a)]
fn div(a: u32, b: u32) -> u32 { a / b }

#[no_panic]
fn safe(a: u32) -> u32 {
    let n = div(a, 4);

    a - n
}

#[test(panic)]
fn broken() {
    div(1, some(0) as u32);
}

#[test]
fn contracts() {
    assert!(safe(100) == 75);
}

#[test]
fn constants() {
    assert!(BIG == 3486784401);
    assert!(TABLE[3] == 9);
    assert!(NAME.len() == 3);
    assert!(PRIMES[4] == 11);

    let a = [0u8; power(2, 5) as usize];

    assert!(a.len() == 32);
}

#[test]
fn macros() {
    let v = 5;

    assert!(square!(10 + 2) == 144);
    assert!(square!(v + 1) == 36);
    assert!(power4!(2) == 16);
    assert!(unless!(v == 5, 1, 2) == 2);
    assert!(repeat3!(v) == 15);
}

// What is known of `r` in one branch does not hold in the other.
fn branches(a: usize, b: usize) -> u8 {
    let t = [1u8; 10];
    let r = a / b;

    if a < 10 { t[r] } else { t[r] }
}

#[test]
fn inside() {
    assert!(branches(9, 1) == 1);
    assert!(branches(90, 10) == 1);
}

#[test(panic)]
fn otherbranch() {
    branches(100, 1);
}

static LIMIT: u32 = 77;

mod inner { pub static PAIR: (u8, [u16; 2]) = (1, [2, 3]); }

#[test]
fn statics() {
    let a = LIMIT;
    let b = &LIMIT;
    let c = &inner::PAIR;

    assert!(a == LIMIT && *b + 1 == 78 && LIMIT < 100);
    assert!(inner::PAIR.1[1] == 3 && c.0 == 1);
}
