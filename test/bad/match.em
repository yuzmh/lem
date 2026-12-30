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
        200..=255 => {},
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
