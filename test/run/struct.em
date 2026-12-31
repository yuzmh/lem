// Structs, tuples and enums.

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
fn parts_of_parts() {
    let mut a = (1, ((2, 3.5), 4));

    a.1.0.0 += 5;
    assert!(a.1.0.0 == 7 && a.1.0.1 == 3.5 && a.1.1 == 4);
}
