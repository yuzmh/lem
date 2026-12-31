// What is computed while the program is compiled, and statics.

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

#[test]
fn constants() {
    assert!(BIG == 3486784401);
    assert!(TABLE[3] == 9);
    assert!(NAME.len() == 3);
    assert!(PRIMES[4] == 11);

    let a = [0u8; power(2, 5) as usize];

    assert!(a.len() == 32);
}

static LIMIT: u32 = 77;

mod inner {
    pub static PAIR: (u8, [u16; 2]) = (1, [2, 3]);
}

#[test]
fn statics() {
    let a = LIMIT;
    let b = &LIMIT;
    let c = &inner::PAIR;

    assert!(a == LIMIT && *b + 1 == 78 && LIMIT < 100);
    assert!(inner::PAIR.1[1] == 3 && c.0 == 1);
}

static NUMBERS: [u32; 4000] = [7; 4000];
static ZEROS: [u64; 4000] = [0; 4000];
static BYTES: [u8; 5000] = [0xab; 5000];
static TEXTS: [&str; 3] = ["one", "", "three"];

fn sum(all: &[u32]) -> u32 {
    let mut sum = 0u32;

    for x in all {
        sum += *x;
    }

    sum
}

#[test]
fn repeated() {
    assert!(sum(&NUMBERS) == 28000);
    assert!(BYTES[4999] == 0xab);
}

#[test]
fn empty() {
    assert!(ZEROS[3999] == 0);
}

#[test]
fn texts() {
    assert!(TEXTS[0].len() == 3);
    assert!(TEXTS[1].len() == 0);
    assert!(TEXTS[2].len() == 5);
}

const fn whole(x: f64) -> i32 {
    x as i32
}

const fn order(a: i32, b: i32) -> u32 {
    match a <=> b {
        Less => 0,
        Same => 1,
        Greater => 2,
    }
}

const fn middle(a: &[u32]) -> u32 {
    let b = &a[1..3];

    b[0] + b[1]
}

const DOWN: i32 = whole(-3.7);
const FULL: u8 = 300.5f64 as u8;
const HALF: f64 = 7u32 as f64 / 2.0;
const LEAST: i8 = -1000.0f32 as i8;
const SHORT: f32 = 0.1f64 as f32;
const ORDERS: u32 = order(3, 2) * 100 + order(2, 2) * 10 + order(1, 2);
const MIDDLE: u32 = middle(&[1, 2, 3, 4]);

#[test]
fn casts() {
    assert!(DOWN == -3 && FULL == 255 && HALF == 3.5 && LEAST == -128 && SHORT == 0.1f32);
    assert!(ORDERS == 210 && MIDDLE == 5);
}
