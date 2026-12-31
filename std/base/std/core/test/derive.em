#[derive(Clone, Copy, Debug, Default, Equal, Hash, Order)]
struct Point {
    x: i32,
    y: i32,
}

#[derive(Clone, Debug, Default, Equal, Hash, Order)]
struct Pair<A, B> {
    a: A,
    b: B,
}

#[derive(Clone, Debug, Default, Equal, Hash, Order)]
enum Shape {
    Empty,
    Circle(u32),
    Rect { w: u32, h: u32 },
}

fn hash_of<T: Hash>(x: T) -> u64 {
    x.hash(0)
}

#[test]
fn equality_and_order() {
    let a = Point { x: 1, y: 2 };

    assert!(a == Point { x: 1, y: 2 } && a != Point { x: 1, y: 3 });
    assert!(a < Point { x: 2, y: 0 } && a < Point { x: 1, y: 3 });
    same!(a <=> a, Ordering::Same);
    same!((a <=> a).then(Less), Less);
    same!(Less.reverse(), Greater);
    assert!(Shape::Empty < Shape::Circle(0) && Shape::Circle(9) < Shape::Rect { w: 0, h: 0 });
    assert!(Shape::Rect { w: 1, h: 2 } < Shape::Rect { w: 1, h: 3 });
    assert!(Shape::Circle(1) != Shape::Circle(2) && Shape::Empty == Shape::Empty);
    assert!(Pair { a: "a", b: 1 } < Pair { a: "b", b: 0 });
}

fn beginning<T: Default>() -> T {
    T::default()
}

#[test]
fn copies_and_beginnings() {
    let s = Shape::Rect { w: 1, h: 2 };

    assert!(s.clone() == s);
    same!(Point::default(), Point { x: 0, y: 0 });
    assert!(Shape::default() == Shape::Empty);
    assert!(Pair::<u8, bool>::default() == Pair { a: 0, b: false });
    let t: (u32, f64, bool) = beginning();

    assert!(t == (0, 0.0, false));
}

#[test]
fn hashes() {
    let a = Point { x: 1, y: 2 };

    same!(hash_of(a), hash_of(Point { x: 1, y: 2 }));
    differ!(hash_of(a), hash_of(Point { x: 2, y: 1 }));
    differ!(hash_of(Shape::Circle(0)), hash_of(Shape::Empty));
    differ!(hash_of((1u32, 2u32)), hash_of((2u32, 1u32)));
    differ!(hash_of("ab"), hash_of("ab\0"));
    differ!(hash_of([0u8; 8]), hash_of([0u8; 9]));
    let long = "a long text of more than eight bytes";

    same!(hash_of(long), hash_of("a long text of more than eight bytes"));
    differ!(hash_of(1.5), hash_of(2.5));
    differ!(hash_of(1u128 << 100), hash_of(0u128));
}

#[test]
fn hashes_spread() {
    // Each bit of a small number changes about half of the bits of its hash.
    for bit in 0u32..64 {
        let changed = (hash_of(0u64) ^ hash_of(1u64 << bit)).count_ones();

        assert!(changed > 10 && changed < 54);
    }
}

#[test]
fn tuples() {
    assert!((1, 2) == (1, 2) && (1, 2) != (1, 3) && (1, 9) < (2, 0));
    assert!((1, "a", 'b').clone() == (1, "a", 'b'));
}

#[test]
fn helpers() {
    assert!(matches!(Some(1), Some(1) | None) && !matches!(Some(2), Some(1) | None));
    same!(dbg!(3 + 4), 7);
    same!(core::cmp::min(2, 1), 1);
    same!(core::cmp::max(2, 1), 2);
}

#[test(panic)]
fn different_values_end_the_program() {
    same!(1, 2);
}

#[test(panic)]
fn equal_values_end_the_program() {
    differ!(1, 1);
}

#[test(panic)]
fn code_that_is_not_there() {
    todo!();
}
