// Patterns that leave something out.

enum Shape {
    Circle(u32),
    Square { side: u32 },
    Empty,
}

fn exhaustive(s: Shape) {
    match s { //! does not cover all values
        Circle(0) => {},
        Square { .. } => {},
        Empty => {},
    }
}

fn numbers(x: u8) {
    match x { //! does not cover all values
        0..200 => {},
        201..=255 => {},
    }
}

fn pairs(x: (bool, bool)) {
    match x { //! does not cover all values
        (true, _) => {},
        (_, true) => {},
    }
}

fn all_pairs(x: (bool, bool)) {
    match x {
        (true, _) => {},
        (_, true) => {},
        (false, false) => {},
    }
}

fn outside() {
    break; //! this is not in a loop
}

struct Owner {
    n: u32,
}

impl Drop for Owner {
    fn drop(&mut self) {}
}

enum Sum {
    Left(u32),
    Right(u8),
    Nothing,
}

fn lengths(s: &[u32]) {
    match s { //! does not cover all values
        [] => {},
        [_] => {},
    }
}

fn ends(s: &[bool]) {
    match s { //! does not cover all values
        [] => {},
        [true, ..] => {},
        [.., false] => {},
    }
}

fn long(s: [u32; 2]) {
    let [a, b, c] = s; //! does not fit
}

fn rest(s: [Owner; 3]) {
    let [a, r @ ..] = s;
    let c = s; //! `s` has no value here
}

fn owners(s: [Owner; 2]) {
    let [a, b] = s;
    let c = s; //! `s` has no value here
}

fn halves(s: &mut [u32]) {
    if let [a, rest @ ..] = s {
        let r = &mut s[0]; //! borrowed with &mut

        *a = 1;
        *r = 2;
        rest[0] = 3;
    }
}

fn same(s: Sum) -> u32 {
    match s {
        Left(n) | Nothing => 1, //! need the same names
        _ => 2,
    }
}

fn types(s: Sum) -> u32 {
    match s {
        Left(n) | Right(n) => 1, //! not the same in all patterns
        _ => 2,
    }
}

fn without(o: Option<u32>) {
    let Some(x) = o; //! use `else` or `if let`
}

fn staying(o: Option<u32>) {
    let Some(x) = o else {}; //! has to leave
}

fn hidden(o: Option<u32>) -> u32 {
    if let Some(x) = o { 1 } else { x } //! there is no `x`
}

fn both(o: Option<Owner>) {
    if let all @ Some(x) = o {} //! its parts can have no names
}

fn far() {
    'a: loop {
        break 'b; //! has the label `'b`
    }
}

fn again() {
    'a: {
        continue 'a; //! only a loop can go on
    }
}

fn parameter(Some(x): Option<u32>) -> u32 { //! this pattern does not cover all values
    x
}

fn path(s: Shape) -> u32 {
    let whole = Whole { side: 1 };

    match whole {
        Whole::Square { side } => side, //! this pattern does not fit a `Whole`
    }
}

struct Whole {
    side: u32,
}
