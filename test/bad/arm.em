// What the condition of an arm cannot do with the value that the arm moves.

struct Box {
    at: *mut u32,
}

impl Drop for Box {
    fn drop(&mut self) {}
}

fn eat(b: Box) {}

fn guarded(o: Option<Box>) {
    match o {
        Some(b) if eats(b) => {}, //! cannot be moved out of what contains it
        _ => {},
    }
}

fn eats(b: Box) -> bool {
    eat(b);
    true
}

fn changed(mut o: Option<Box>) {
    match o {
        Some(b) if { o = None; true } => eat(b), //! cannot change what `match` looks at
        _ => {},
    }
}

fn gone(o: Option<Box>) {
    match o {
        Some(b) if { let x = o; true } => eat(b), //! `o` has no value here
        _ => {},
    }
}

fn mutable(o: Option<Box>, other: Box) {
    match o {
        Some(mut b) if { b = other; true } => eat(b), //! this cannot change
        _ => {},
    }
}

fn afterwards(o: Option<Box>) {
    match o {
        Some(b) if true => eat(b),
        _ => {},
    }

    let x = o; //! `o` may have been moved before
}

fn untouched(mut o: Option<&u32>) {
    match o {
        None => {},
        Some(_) if { o = None; false } => {}, //! cannot change what `match` looks at
        Some(x) => println!(*x),
    }
}

fn texts(x: &str) -> u32 {
    match x { //! does not cover all values of `&str`
        "a" => 1,
    }
}
