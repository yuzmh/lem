// Functions as values, closures and objects.

fn double(x: i32) -> i32 { x * 2 }
fn negate(x: i32) -> i32 { -x }

fn apply(f: fn(i32) -> i32, x: i32) -> i32 { f(x) }

#[test]
fn values() {
    let all = [double, negate];
    let mut x = 5;

    for f in &all { x = apply(*f, x); }

    assert!(x == -10);
    assert!(apply(|x| x + 1, 3) == 4);
}

#[test]
fn closures() {
    let n = 10;
    let add = |x| x + n;
    let clamp = |x: u32| -> u32 { if x > 9 { 9 } else { x } };

    assert!(add(5) == 15 && clamp(20) == 9);
}

#[test]
fn counting() {
    let mut n = 0u32;
    let mut add = |by: u32| { n += by; };

    add(2);
    add(3);

    assert!(n == 5);
}

fn map<T: Copy, F: fn(T) -> T>(a: &mut [T], f: F) {
    for x in a { *x = f(*x); }
}

fn count<F: fn(u32) -> bool>(n: u32, good: F) -> u32 {
    let mut all = 0;

    for i in 0..n {
        if good(i) { all += 1; }
    }

    all
}

fn with<T, U, F: fn(T) -> U>(f: F, x: T) -> U { f(x) }

#[test]
fn taking() {
    let mut a = [1, 2, 3];
    let by = 10;

    map(&mut a, |x| x * by);
    assert!(a[2] == 30 && count(10, |i| i % 3 == 0) == 4);
    map(&mut a, double);
    assert!(a[0] == 20);

    let mut calls = 0;

    assert!(count(4, |_i| { calls += 1; true }) == 4 && calls == 4);
    assert!(with(|x| x as u8 + 1, 5i64) == 6u8);

    let late = |x| x > 2;

    assert!(count(5, late) == 2);
}

struct Loud { at: &mut u32 }

impl Drop for Loud {
    fn drop(&mut self) { *self.at += 1; }
}

fn once<F: fn()>(f: F) { f(); }
fn eat(l: Loud) {}

#[test]
fn moving() {
    let mut n = 0u32;

    {
        let l = Loud { at: &mut n };

        once(|| eat(l));
    }

    assert!(n == 1);

    {
        let l = Loud { at: &mut n };
        let _f = || eat(l);
    }

    assert!(n == 2);
}

fn nested(n: i32) -> i32 {
    let outer = |a: i32| {
        let inner = |b: i32| a * b + n;

        inner(3) + inner(4)
    };

    outer(2)
}

#[test]
fn inner() {
    assert!(nested(1) == 16);

    let pair = |(a, b): (i32, i32)| a - b;

    assert!(pair((5, 3)) == 2);

    let first = |a: i32| { if a > 5 { return 1; } 2 };

    assert!(first(6) == 1 && first(5) == 2);
}

struct Table { run: fn(i32) -> i32, name: &str }

const TABLE: [Table; 2] = [Table { run: double, name: "double" }, Table { run: negate, name: "neg" }];
static BOTH: [fn(i32) -> i32; 2] = [negate, double];
const NAMES: [&str; 3] = ["a", "bc", "def"];
const KNOWN: i32 = apply(double, 4);

#[test]
fn tables() {
    let i = opaque(1);

    assert!((TABLE[i].run)(5) == -5 && (BOTH[i])(5) == 10);
    assert!(NAMES[i].len() == 2 && NAMES[i] == "bc" && TABLE[0].name == "double");
    assert!(KNOWN == 8);
}

#[noinline]
fn opaque(n: usize) -> usize { n }

trait Area {
    fn area(&self) -> u32;
    fn twice(&self) -> u32 { self.area() * 2 }
    fn grow(&mut self, by: u32);
}

struct Square { side: u32 }
struct Rect { w: u32, h: u32 }

impl Area for Square {
    fn area(&self) -> u32 { self.side * self.side }
    fn grow(&mut self, by: u32) { self.side += by; }
}

impl Area for Rect {
    fn area(&self) -> u32 { self.w * self.h }
    fn twice(&self) -> u32 { self.w * self.h * 2 }
    fn grow(&mut self, by: u32) { self.w += by; }
}

fn total(all: &[&dyn Area]) -> u32 {
    let mut sum = 0;

    for a in all { sum += a.area() + a.twice(); }

    sum
}

fn grown(a: &mut dyn Area) -> u32 { a.grow(1); a.area() }

#[test]
fn objects() {
    let mut a = Square { side: 3 };
    let b = Rect { w: 2, h: 5 };

    assert!(total(&[&a, &b]) == 57);
    assert!(grown(&mut a) == 16 && a.side == 4);
}

#[pre(b != 0)]
fn div(a: i32, b: i32) -> i32 { a / b }

#[test]
fn checked() {
    let f = div;

    assert!(f(6, 3) == 2);
}

fn primes() -> &[u32] { &[2, 3, 5, 7] }

struct Names { all: &[&str], sum: u32 }

const LIST: &[Names] = &[Names { all: &["a", "b"], sum: 3 }, Names { all: &[], sum: 4 }];

#[test]
fn constants() {
    assert!(primes()[opaque(3)] == 7);
    assert!(LIST[opaque(0)].all[opaque(1)] == "b" && LIST[1].all.len() == 0 && LIST[1].sum == 4);
}

const FIVE: &u32 = &5;
const NONE: &[u32] = &[];
const PAIR: &(u32, &[u8]) = &(7, &[1, 2]);

fn read(a: &u32) -> u32 { *a }
fn length(a: &[u32]) -> usize { a.len() }

#[test]
fn links() {
    assert!(read(FIVE) == 5 && *FIVE == 5 && length(NONE) == 0);
    assert!(PAIR.0 == 7 && PAIR.1.len() == 2 && PAIR.1[1] == 2);
}

// Traits of our own, for tuples, arrays and many types at once.
trait Size { fn sum(&self) -> u64; }

impl Size for int { fn sum(&self) -> u64 { *self as u64 } }
impl Size for (A, B) { fn sum(&self) -> u64 { self.0.sum() + self.1.sum() } }

impl Size for [T; N] {
    fn sum(&self) -> u64 {
        let mut all = N as u64 * 100;

        for x in self { all = all +% x.sum(); }

        all
    }
}

#[test]
fn heads() {
    assert!((1u8, 2u32).sum() == 3 && [1u8, 2, 3].sum() == 306);
    assert!(([1u16], (4i32, 5u64)).sum() == 110);
}
