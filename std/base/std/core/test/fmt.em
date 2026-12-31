use core::fmt::Buffer;

#[derive(Debug)]
struct Point {
    x: i32,
    y: i32,
}

#[derive(Debug)]
struct Pair(u8, bool);

#[derive(Debug)]
struct Nothing;

#[derive(Debug)]
enum Shape {
    Empty,
    Circle(u32),
    Rect { w: u32, h: u32 },
}

// Whether `x` is written as `want`.
fn shows<T: Debug>(x: T, want: &str) {
    let mut to = Buffer::<200>::new();

    x.debug(&mut to);
    same!(to.text(), want);
}

#[test]
fn integers_of_each_width() {
    shows(0u8, "0");
    shows(-128i8, "-128");
    shows(65535u16, "65535");
    shows(u64::max_value(), "18446744073709551615");
    shows(i64::min_value(), "-9223372036854775808");
    shows(u128::max_value(), "340282366920938463463374607431768211455");
    shows(i128::min_value(), "-170141183460469231731687303715884105728");
    shows(10000000000000000000u128, "10000000000000000000");
    shows(7usize, "7");
}

#[test]
fn values_and_what_holds_them() {
    shows(true, "true");
    shows([1, 2, 3], "[1, 2, 3]");
    shows([0u8; 0], "[]");
    shows((1, "a", false), "(1, a, false)");
    shows(Some(2), "Some(2)");
    shows(Option::<u8>::None, "None");
    shows(Result::<u8, &str>::Err("no"), "Err(no)");
}

#[test]
fn derived() {
    shows(Point { x: 1, y: -2 }, "Point { x: 1, y: -2 }");
    shows(Pair(3, false), "Pair(3, false)");
    shows(Nothing, "Nothing");
    shows(Shape::Empty, "Empty");
    shows(Shape::Circle(4), "Circle(4)");
    shows(Shape::Rect { w: 1, h: 2 }, "Rect { w: 1, h: 2 }");
}

#[test]
fn several_at_once() {
    let mut to = Buffer::<32>::new();

    write!(&mut to, "a ", 1, " b ");
    writeln!(&mut to, 2);

    same!(to.text(), "a 1 b 2\n");
}

#[test]
fn a_full_buffer_cuts_between_characters() {
    let mut to = Buffer::<5>::new();

    write!(&mut to, "abcd\u{e9}");
    assert!(to.is_cut());
    same!(to.text(), "abcd");
    same!(to.bytes().len(), 5);

    to.clear();
    assert!(!to.is_cut() && to.text() == "");
}

#[test]
fn pointers_are_addresses() {
    let mut to = Buffer::<32>::new();

    write!(&mut to, 0x1234 as usize as *const u8);
    assert!(to.text().starts_with("0x") && to.text().ends_with("1234"));
}

#[test]
fn printing_long_and_short_pieces() {
    let long = [120u8; 700];

    println!(core::utf8::check(&long).get(), " ", 1);
    eprint!("short ", 2.5, "\n");
    print!();
}
