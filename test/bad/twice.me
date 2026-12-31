// Names that are there twice, and what has a meaning only once.

fn params(x: u32, x: u8) {} //! there already is a `x` here

fn in_a_pattern(p: (u32, u32)) {
    let (a, a) = p; //! there already is a `a` here
}

fn in_a_closure() {
    let f = |a: u32, (b, a): (u32, u32)| b; //! there already is a `a` here
}

struct Types<T, T>(T); //! there already is a `T` here

trait Functions {
    fn a();
    fn a(); //! there already is a `a` here
}

struct Twice {}

impl Twice {
    fn a() {}
    fn a() {} //! the type already has a function `a`
}

trait Empty {}

impl Empty for Twice {}

impl Empty for Twice {} //! the type already has an impl of this trait

#[expose]
fn open() {}

mod inner {
    #[expose]
    fn open() {} //! `open` is exposed already
}
