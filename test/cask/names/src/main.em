//! A module can have the name of a group of types, or of a function for macros.

const fn said() -> Expr {
    text("a")
}

macro letter() -> Expr {
    said()
}

fn main() {
    let x: float::Half = 0;

    assert!(1.5.twice() == 3.0);
    assert!(letter!().len() == 1 && text::long() == 2 && x.none());
}
