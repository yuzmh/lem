use std::term::{self, Style};

#[test]
fn a_file_that_is_no_terminal() {
    assert!(!term::tty(100));
}

#[test]
fn a_size_only_for_a_terminal() {
    match term::size() {
        Some((columns, rows)) => assert!(term::tty(1) && columns > 0 && rows > 0),
        None => {}
    }
}

#[test]
fn colors_only_for_a_terminal() {
    let red = term::style("lemon", Style::Red);

    if term::tty(1) {
        assert!(*red == "lemon" || *red == "\x1b[31mlemon\x1b[0m");
    } else {
        same!(&*red, "lemon");
    }
}
