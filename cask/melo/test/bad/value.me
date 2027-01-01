// Values, calls and patterns that do not fit.

struct Pair {
    a: u32,
    b: u32,
}

struct Other {
    a: u32,
}

mod inner {
    pub struct Closed {
        a: u32,
        pub b: u32,
    }
}

enum Kind {
    One(u32),
    None,
}

fn rest_of(t: Other) -> Pair {
    Pair { a: 1, ..t } //! this is a `Other`, and not a `Pair`
}

fn closed(c: inner::Closed) -> inner::Closed {
    inner::Closed { b: 1, ..c } //! the field `a` is private
}

fn apart(c: inner::Closed) {
    let inner::Closed { a, b } = c; //! the field `a` is private
}

fn unnamed() -> Pair {
    Pair(1, 2) //! these values need names
}

fn fields(p: Pair) {
    let Pair { a } = p; //! some fields are missing
}

fn no_field(p: Pair) {
    let Pair { a, c, .. } = p; //! there is no field `c`
}

fn number(k: Kind) -> u32 {
    k as u32 //! a variant of `Kind` has values
}

fn variant(k: Kind) {
    match k {
        Kind::Two => {}, //! `Kind` has no variant `Two`
        _ => {}
    }
}

fn many(all: [u32; 5]) {
    let [.., a, ..] = all; //! there is one `..` in a list at most
}

fn nothing(x: u8) {
    match x {
        5..=1 => {}, //! nothing is in this range
        _ => {}
    }
}

fn elements(x: u32) {
    x[0]; //! `u32` has no elements
}

fn empty() {
    let x = []; //! nothing tells the type of this empty array
}

fn closure() {
    let g = |x: u32| x;
    g(1, 2); //! this function has 1 parameters, and not 2
}

fn typed(x: u32) {
    x::<u8>; //! there is no `x` here
}
