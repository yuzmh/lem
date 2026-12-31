use alloc::{format, Str};

#[test]
fn grows() {
    let mut s = Str::new();

    s += "h";
    s.push(0xe9);
    s.push('!');
    writeln!(&mut s, 1 + 1);

    assert!(*s == *"h\u{e9}!2\n" && s.len() == 6);
    s.trunc(1);
    assert!(*s == *"h");
    s.clear();
    assert!(s.empty());
}

#[test]
fn all_that_texts_can_do() {
    let s = Str::from("  key = value ");

    same!(s.trim(), "key = value");
    same!(s.trim().cut(" = ").get().1, "value");
    assert!(s.has("key") && s.bytes().len() == 14);
}

#[test]
fn compared_and_copied() {
    let a = Str::from("a");
    let b = a.clone();

    assert!(a == b && a < Str::from("b"));
    same!(a.hash(1), b.hash(1));
    assert!(Str::default().empty() && Str::with(10).empty());
}

#[test]
fn formatted() {
    let s = format!("n = ", 5, ", ", true);

    assert!(*s == *"n = 5, true");
    same!(*format!(), *"");
}

#[test]
fn joined() {
    let parts = ["a", "b", "c"];

    same!(*Str::join(&parts, ", "), *"a, b, c");
    same!(*Str::join("x y".split(" "), "+"), *"x+y");
    same!(*Str::join(&[Str::from("q"), Str::new()], "-"), *"q-");
}

#[test]
fn each_width_of_characters() {
    let mut s = Str::new();

    let all = [0x61u32, 0x7f, 0x80, 0x7ff, 0x800, 0xffff, 0x10000, 0x10ffff];

    for c in &all {
        s.push(*c);
    }

    same!(s.len(), 1 + 1 + 2 + 2 + 3 + 3 + 4 + 4);
    assert!(core::utf8::check(s.bytes()).some());
    same!(core::iter::count(s.chars()), 8);
}

#[test(panic)]
fn cut_inside_a_character() {
    let mut s = Str::from("\u{e9}");

    s.trunc(1);
}
