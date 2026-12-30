use alloc::{format, String};

#[test]
fn grows() {
    let mut s = String::new();

    s += "h";
    s.push(0xe9);
    s.push('!');
    writeln!(&mut s, 1 + 1);

    assert!(*s == *"h\u{e9}!2\n" && s.len() == 6);
    s.truncate(1);
    assert!(*s == *"h");
    s.clear();
    assert!(s.is_empty());
}

#[test]
fn all_that_texts_can_do() {
    let s = String::from("  key = value ");

    same!(s.trim(), "key = value");
    same!(s.trim().split_once(" = ").get().1, "value");
    assert!(s.contains("key") && s.bytes().len() == 14);
}

#[test]
fn compared_and_copied() {
    let a = String::from("a");
    let b = a.clone();

    assert!(a == b && a < String::from("b"));
    same!(a.hash(1), b.hash(1));
    assert!(String::default().is_empty() && String::with(10).is_empty());
}

#[test]
fn formatted() {
    let s = format!("n = ", 5, ", ", true);

    assert!(*s == *"n = 5, true");
    same!(*format!(), *"");
}

#[test(panic)]
fn cut_inside_a_character() {
    let mut s = String::from("\u{e9}");

    s.truncate(1);
}
