// Numbers, control flow, structs and enums.

struct Point {
    x: i32,
    y: i32,
}

impl Point {
    fn new(x: i32, y: i32) -> Self {
        Self { x, y }
    }

    fn dot(&self, other: &Point) -> i32 {
        self.x * other.x + self.y * other.y
    }

    fn shift(&mut self, by: i32) {
        self.x += by;
        self.y += by;
    }
}

struct Pair(u8, u64);

enum Shape {
    Circle(f64),
    Rect { w: f64, h: f64 },
    Empty,
}

fn area(s: &Shape) -> f64 {
    match s {
        Shape::Circle(r) => 3.0 * *r * *r,
        Shape::Rect { w, h } => *w * *h,
        Empty => 0.0,
    }
}

#[derive(Copy)]
enum Color {
    Red,
    Green = 5,
    Blue,
}

fn fib(n: u32) -> u64 {
    if n < 2 { n as u64 } else { fib(n - 1) + fib(n - 2) }
}

fn classify(n: i32) -> i32 {
    match n {
        0 => 100,
        1 | 2 | 3 => 200,
        10..20 => 300,
        x if x < 0 => -x,
        _ => 400,
    }
}

#[test]
fn arithmetic() {
    assert!(7 / 2 == 3);
    assert!(-7 / 2 == -3);
    assert!(-7 % 3 == -1);
    assert!(1 + 2 * 3 == 7);
    assert!((1 << 4) | 3 == 19);
    assert!(0xffu8 +% 1 == 0);
    assert!(0u8 -% 1 == 255);
    assert!(200u8 *% 2 == 144);
    assert!(!0u8 == 255);
    assert!(-128i8 as u8 == 128);
    assert!(300u16 as u8 == 44);
    assert!(-1i32 as u64 == 0xffff_ffff_ffff_ffff);
    assert!(3.99 as i32 == 3);
    assert!(1e20 as i32 == 2147483647);
    assert!(-1.0 as u8 == 0);
    assert!('a' == 97);
    assert!(true as u8 == 1);
    assert!(-8i32 >> 1 == -4);
}

#[test]
fn wide() {
    let a: u128 = 0xffff_ffff_ffff_ffff_ffff;
    let b = a * 3 / 7;

    assert!(b == 518_111_065_549_126_789_159_789);
    assert!(a % 10 == 5);

    let c: i128 = -170141183460469231731687303715884105728;

    assert!(c < 0);
    assert!(c + 1 == -170141183460469231731687303715884105727);
}

#[test]
fn structs() {
    let mut p = Point::new(3, 4);

    p.shift(1);
    assert!(p.dot(&Point { x: 1, y: 10 }) == 54);

    let q = Pair(3, 1 << 40);

    assert!(q.0 == 3 && q.1 == 1099511627776);

    let t = (1u8, (2u16, 3u32));

    assert!((t.1).1 == 3);

    let (a, (b, _)) = t;

    assert!(a as u16 + b == 3);
}

#[test]
fn enums() {
    assert!(area(&Shape::Circle(2.0)) == 12.0);
    assert!(area(&Shape::Rect { w: 2.0, h: 4.5 }) == 9.0);
    assert!(area(&Shape::Empty) == 0.0);

    let c = Color::Blue;

    assert!(c as i32 == 6);
    assert!(c != Color::Red);
    assert!(Color::Green as u8 == 5);
}

#[test]
fn matching() {
    assert!(classify(0) == 100);
    assert!(classify(3) == 200);
    assert!(classify(19) == 300);
    assert!(classify(20) == 400);
    assert!(classify(-7) == 7);
}

#[test]
fn loops() {
    let mut n = 0;

    for i in 0..10 {
        if i == 3 { continue; }
        if i == 7 { break; }
        n += i;
    }

    assert!(n == 18);

    let mut last = 0u8;

    for i in 250u8..=255 {
        last = i;
    }

    assert!(last == 255);

    let mut k = 0;
    let found = loop {
        k += 1;

        if k * k > 50 { break k; }
    };

    assert!(found == 8);

    let mut x = 100;

    while x > 1 {
        x = x / 3;
    }

    assert!(x == 1);
    assert!(fib(15) == 610);
}

#[test]
fn arrays() {
    let mut a = [0u32; 8];

    for i in 0..8 {
        a[i] = (i * i) as u32;
    }

    let mut total = 0;

    for x in &a {
        total += *x;
    }

    assert!(total == 140);

    for x in &mut a {
        *x += 1;
    }

    assert!(a[7] == 50);

    let part = &a[2..5];

    assert!(part.len() == 3 && part[0] == 5);

    let b = [[1, 2, 3], [4, 5, 6]];

    assert!(b[1][2] == 6 && b.len() == 2);
}

#[test]
fn texts() {
    let s = "h\u{e9}\n";

    assert!(s.len() == 4);
    assert!(#[unsafe(mem)] *(s as *const u8) == 'h' as u8);
}

#[test]
fn shadow() {
    let x = 1;
    let x = x + 1;

    {
        let x = x * 10;

        assert!(x == 20);
    }

    assert!(x == 2);

    let y;

    if x == 2 { y = 5; } else { y = 6; }

    assert!(y == 5);
}

#[noinline]
fn some(n: u8) -> u8 { n }

#[test(panic)]
fn overflow() {
    let x = some(255) + 1;
}

#[test(panic)]
fn bounds() {
    let a = [1, 2, 3];
    let i = some(3) as usize;

    assert!(a[i] == 0);
}

#[test(panic)]
fn zero() {
    assert!(10 / some(0) == 0);
}

#[test(panic)]
fn negative() {
    let x = -(some(128) as i8);
}

#[test(panic)]
fn stop() {
    panic!();
}
