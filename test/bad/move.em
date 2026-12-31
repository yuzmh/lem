// Values that are gone, or not there yet.

struct Box {
    at: *mut u32,
}

impl Drop for Box {
    fn drop(&mut self) {}
}

struct Pair {
    a: Box,
    b: Box,
}

enum Option<T> {
    Some(T),
    None,
}

fn eat(b: Box) {}
fn new() -> Box {
    Box {
        at: 0usize as *mut u32,
    }
}

fn again() {
    let b = new();

    eat(b);
    eat(b); //! `b` has no value here
}

fn maybe(c: bool) {
    let b = new();

    if c {
        eat(b);
    }

    eat(b); //! `b` may have been moved before
}

fn looped() {
    let b = new();

    for i in 0..2 {
        eat(b); //! `b` may have been moved before
    }
}

fn field(p: Pair) {
    eat(p.a); //! cannot be moved out of
}

fn behind(b: &Box) {
    eat(*b); //! cannot be moved out of
}

fn element() {
    let a = [new(), new()];

    eat(a[0]); //! cannot be moved out of
}

fn unset(c: bool) -> u32 {
    let x: u32;

    if c {
        x = 1;
    }

    x //! `x` may have no value here
}

fn never_set() -> u32 {
    let x;

    x //! `x` has no value here
}

fn set_twice() {
    let x;

    x = 1;
    x = 2; //! may already have a value
}

fn fixed_() {
    let x = 1;

    x = 2; //! `x` is not `mut`
}

fn param(x: u32) {
    x += 1; //! `x` is not `mut`
}

fn shared(x: &u32) {
    *x = 1; //! `x` is not mutable
}

fn nested(x: &&mut u32) {
    **x = 1; //! `x` is not mutable
}

fn taken_apart() {
    let Box { at } = new();
    let o = Option::Some(new());

    match o {
        Some(b) => eat(b),
        None => {},
    }
    match o {
        Some(b) => eat(b), //! `o` may have been moved before
        None => {},
    }
}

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
        Some(b) if { o = None; true } => eat(b), //! `o` cannot change, because it is borrowed
        _ => {},
    }
}

fn gone(o: Option<Box>) {
    match o {
        Some(b) if { let x = o; true } => eat(b), //! `o` cannot be moved, because it is borrowed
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

mod break_uninit {
    fn f(c: bool) -> u32 {
        let x: u32;
        loop {
            if c {
                break;
            }
            x = 1;
            break;
        }
        x //! `x` may have no value here
    }
}

mod move_loop_break {
    fn e(b: Box) {}
    fn f(c: bool) {
        let b = new();
        loop {
            e(b); //! `b` may have been moved before
            if c {
                break;
            }
        }
    }
}

mod deref_box_partial {
    struct T {
        b: Box,
        n: u32,
    }

    fn e(b: Box) {}
    fn f() {
        let t = T { b: new(), n: 1 };
        let T { b, .. } = t;
        e(b);
        let u = t.n; //! `t` has no value here
        let v = &t;
        let w = v.b.at;
    }
}

mod move_behind {
    struct M {
        b: Box,
    }

    fn e(b: Box) {}
    fn f(m: &M) {
        let M { b } = *m; //! a `move_behind::M` cannot be moved out of what contains it
        e(b);
    }
}

mod move_behind2 {
    fn e(b: Box) {}
    fn f(m: &Option<Box>) {
        match *m {
            Some(b) => e(b), //! cannot be moved out of what contains it
            None => {},
        }
    }
}
