// The derives of core, macros for items, and texts.

#[derive(Clone, Equal, Order, Hash, Debug, Default)]
struct Point { x: i32, y: i32 }

#[derive(Clone, Equal, Order, Hash, Debug, Default)]
struct Pair<T>(T, u8);

#[derive(Clone, Equal, Order, Hash, Debug, Default)]
enum Shape { Dot, Circle(u32), Box { w: u8, at: Point } }

#[derive(Copy, Equal, Order, Debug)]
enum Color { Red, Green = 5, Blue }

// Keeps a text for the tests.
struct Text { all: [u8; 128], n: usize }

impl Write for Text {
    fn write(&mut self, text: &[u8]) {
        for x in text { self.all[self.n] = *x; self.n += 1; }
    }
}

fn shows<T: Debug>(x: &T, want: &str) -> bool {
    let mut to = Text { all: [0; 128], n: 0 };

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

    let b = Shape::Box { w: 1, at: a.clone() };

    assert!(b == b.clone() && b != Shape::Box { w: 1, at: Point { x: 0, y: 0 } });
    assert!(Color::Red != Color::Blue && Some(3) == Some(3) && Some(1u8) != None);
}

#[test]
fn order() {
    assert!(Point { x: 1, y: 9 } < Point { x: 2, y: 0 });
    assert!(Point { x: 1, y: 9 } > Point { x: 1, y: 8 });
    assert!((Point { x: 1, y: 1 } <=> Point { x: 1, y: 1 }) == Ordering::Same);
    assert!(Shape::Dot < Shape::Circle(0) && Shape::Circle(9) < Shape::Circle(10));
    assert!(Shape::Circle(9) < Shape::Box { w: 0, at: Point::default() });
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
    assert!(shows(&Shape::Box { w: 3, at: Point::default() }, "Box { w: 3, at: Point { x: 0, y: 0 } }"));
    assert!(shows(&Color::Blue, "Blue") && shows(&Some(1u8), "Some(1)"));
    assert!(shows(&[1u8, 2], "[1, 2]") && shows(&"abc", "abc"));
    assert!(shows(&-9223372036854775808i64, "-9223372036854775808"));
    assert!(shows(&340282366920938463463374607431768211455u128, "340282366920938463463374607431768211455"));
    assert!(shows(&10000000000000000000000u128, "10000000000000000000000"));
    assert!(shows(&-7i128, "-7") && shows(&0u128, "0"));
    assert!(shows(&0.1f64, "0.1") && shows(&1.5f32, "1.5") && shows(&-2.0f64, "-2"));
    assert!(shows(&0.1f32, "0.1") && shows(&1e300f64, "1e+300"));
}

#[test]
fn prints() { print!("a", 1, " "); println!(Point { x: 1, y: 2 }, " and ", 2.5f64); }

// Items that macros make.

macro getter(name: Expr, of: Type, value: Expr) -> Items {
    quote { impl Text { fn $name(&self) -> $of { let n = self.n; $value + n as $of } } }
}

getter!(first, u32, 1);
getter!(second, u64, 2);

macro table(name: Expr, all: [Expr]) -> Items {
    let mut list = quote {};

    for i in 0..all.len() { list = list + all[i]; }

    quote {
        const $name: [u32; ${number(all.len())}] = [$list];

        fn total() -> u32 { let mut n = 0; for x in &$name { n += *x; } n }
    }
}

table!(TABLE, 1, 2, 3);

macro twice(item: Item) -> Items {
    let name = ident(item.name());

    quote { $item fn again(x: u32) -> u32 { $name($name(x)) } }
}

#[twice]
fn next(x: u32) -> u32 { x + 1 }

macro kind(t: Type) -> Expr { quote { size_of::<$t>() } }

macro choose(x: Expr, arms: [Expr]) -> Expr {
    let mut all = quote {};

    for i in 0..arms.len() / 2 {
        let from = arms[2 * i];
        let to = arms[2 * i + 1];

        all = all + quote { $from => $to };
    }

    quote { match $x { $all, _ => 0 } }
}

#[test]
fn made() {
    let t = Text { all: [0; 128], n: 1 };

    assert!(t.first() == 2 && t.second() == 3);
    assert!(TABLE[2] == 3 && total() == 6 && again(1) == 3);
    let word = size_of::<usize>();

    assert!(kind!([u16; 4]) == 8 && kind!(&[u8]) == 2 * word && kind!(*mut u8) == word);
    assert!(kind!(Option<u32>) == 8 && kind!((u8, Pair<u8>)) == 3);
    assert!(kind!(fn(u8) -> u8) == word);
    assert!(choose!(3, 1, 10, 3, 30) == 30 && choose!(4, 1, 10) == 0);
}

// Indices of types.

struct Grid { all: [u32; 6] }

impl Index for Grid {
    fn index(&self, at: (usize, usize)) -> &u32 { &self.all[at.0 * 3 + at.1] }
}

impl IndexMut for Grid {
    fn indexmut(&mut self, at: (usize, usize)) -> &mut u32 { &mut self.all[at.0 * 3 + at.1] }
}

struct Two { grids: [Grid; 2] }

impl Index for Two { fn index(&self, at: usize) -> &Grid { &self.grids[at] } }
impl IndexMut for Two { fn indexmut(&mut self, at: usize) -> &mut Grid { &mut self.grids[at] } }

#[test]
fn indices() {
    let mut g = Grid { all: [0, 1, 2, 3, 4, 5] };
    let i = 1usize;

    g[(1, i + 1)] = 9;
    g[(0, 0)] += g[(1, 0)] + 1;
    assert!(g[(1, 2)] == 9 && g[(0, 0)] == 4 && g.all[5] == 9);

    let mut t = Two { grids: [g, Grid { all: [7; 6] }] };

    t[1][(0, 1)] += t[0][(0, 0)];

    let last = &mut t[1][(1, 1)];

    *last = 1;
    assert!(t[1][(0, 1)] == 11 && t.grids[1].all[4] == 1);
}

#[test]
fn tags() {
    assert!(tag(&Color::Blue) == 6 && tag(&Shape::Circle(1)) == 1);
}
