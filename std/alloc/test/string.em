use alloc::{format, String};

#[test]
fn grows_by_texts_and_characters() {
    let mut s = String::from("lime");

    s.push('s');
    s.add(" and ");
    s.push(0x1f34b);
    same!(s.text(), "limes and \u{1f34b}");
    s.truncate(5);
    same!(s, String::from("limes"));
}

#[test]
fn formats_all_that_has_debug() {
    same!(format!("a = ", 1, ", b = ", [2.5, 3.0]).text(), "a = 1, b = [2.5, 3]");
}

#[test]
fn compares_like_its_text() {
    assert!(String::from("a") < String::from("b"));
    same!(String::from("x").hash(1), "x".hash(1));
}

#[test(panic)]
fn cannot_be_cut_in_a_character() {
    let mut s = String::from("\u{e9}");

    s.truncate(1);
}
