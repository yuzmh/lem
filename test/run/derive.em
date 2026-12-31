// What the derives of `core` make.

#[derive(Clone, Equal, Order, Hash, Debug, Default)]
struct Point {
    x: i32,
    y: i32,
}

#[derive(Clone, Equal, Order, Hash, Debug, Default)]
struct Pair<T>(T, u8);

#[derive(Clone, Equal, Order, Hash, Debug, Default)]
enum Shape {
    Dot,
    Circle(u32),
    Box { w: u8, at: Point },
}

#[derive(Copy, Equal, Order, Debug)]
enum Color {
    Red,
    Green = 5,
    Blue,
}

// Keeps a text for the tests.
struct Text {
    all: [u8; 128],
    n: usize,
}

impl Write for Text {
    fn write(&mut self, text: &str) {
        for x in text.bytes() {
            self.all[self.n] = *x;
            self.n += 1;
        }
    }
}

fn shows<T: Debug>(x: &T, want: &str) -> bool {
    let mut to = Text {
        all: [0; 128],
        n: 0,
    };

    x.debug(&mut to);
    to.all[0..to.n] == *want.bytes()
}

#[test]
fn equal() {
    let a = Point { x: 1, y: 2 };

    assert!(a == a.clone() && a != Point { x: 1, y: 3 });
    assert!(Pair(a.clone(), 1) == Pair(a.clone(), 1) && Pair(1u8, 1) != Pair(2, 1));
    assert!(Shape::Dot == Shape::Dot && Shape::Dot != Shape::Circle(1));
    assert!(Shape::Circle(1) == Shape::Circle(1) && Shape::Circle(1) != Shape::Circle(2));

    let b = Shape::Box {
        w: 1,
        at: a.clone(),
    };

    assert!(
        b == b.clone()
            && b != Shape::Box {
                w: 1,
                at: Point { x: 0, y: 0 }
            }
    );
    assert!(Color::Red != Color::Blue && Some(3) == Some(3) && Some(1u8) != None);
}

#[test]
fn order() {
    assert!(Point { x: 1, y: 9 } < Point { x: 2, y: 0 });
    assert!(Point { x: 1, y: 9 } > Point { x: 1, y: 8 });
    assert!((Point { x: 1, y: 1 } <=> Point { x: 1, y: 1 }) == Ordering::Same);
    assert!(Shape::Dot < Shape::Circle(0) && Shape::Circle(9) < Shape::Circle(10));
    assert!(
        Shape::Circle(9)
            < Shape::Box {
                w: 0,
                at: Point::default()
            }
    );
    assert!(Color::Green < Color::Blue && Pair(1u8, 2) <= Pair(1u8, 2));
}

#[test]
fn hash() {
    let a = Shape::Circle(1);

    assert!(a.hash(1) == a.clone().hash(1) && a.hash(1) != a.hash(2));
    assert!(a.hash(1) != Shape::Circle(2).hash(1) && a.hash(1) != Shape::Dot.hash(1));
}

#[test]
fn begins() {
    assert!(Point::default() == Point { x: 0, y: 0 } && Shape::default() == Shape::Dot);
    assert!(Pair::<Point>::default().1 == 0);
}

#[test]
fn texts() {
    assert!(shows(&Point { x: -1, y: 20 }, "Point { x: -1, y: 20 }"));
    assert!(shows(&Pair(true, 7), "Pair(true, 7)"));
    assert!(shows(&Shape::Dot, "Dot") && shows(&Shape::Circle(0), "Circle(0)"));
    assert!(shows(
        &Shape::Box {
            w: 3,
            at: Point::default()
        },
        "Box { w: 3, at: Point { x: 0, y: 0 } }"
    ));
    assert!(shows(&Color::Blue, "Blue") && shows(&Some(1u8), "Some(1)"));
    assert!(shows(&[1u8, 2], "[1, 2]") && shows(&"abc", "abc"));
    assert!(shows(&-9223372036854775808i64, "-9223372036854775808"));
    assert!(shows(
        &340282366920938463463374607431768211455u128,
        "340282366920938463463374607431768211455"
    ));
    assert!(shows(
        &10000000000000000000000u128,
        "10000000000000000000000"
    ));
    assert!(shows(&-7i128, "-7") && shows(&0u128, "0"));
    assert!(shows(&0.1f64, "0.1") && shows(&1.5f32, "1.5") && shows(&-2.0f64, "-2"));
    assert!(shows(&0.1f32, "0.1") && shows(&1e300f64, "1e+300"));
}

#[test]
fn tags() {
    assert!(__tag(&Color::Blue) == 6 && __tag(&Shape::Circle(1)) == 1);
}

#[derive(Clone)]
struct Holder<T> { value: T }

#[test]
fn references() {
    let n = 5u32;
    let a = Holder { value: &n };
    let b: Holder<&u32> = a.clone();
    let all = alloc::vec!(&n, &n).clone();

    assert!(*b.value == 5 && *all[1] == 5);
}
