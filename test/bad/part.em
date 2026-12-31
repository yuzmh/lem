// Fields that are moved out of a variable, and what is left of it.

struct Box {
    at: *mut u32,
}

impl Drop for Box {
    fn drop(&mut self) {}
}

struct Pair {
    a: Box,
    b: Box,
    n: u32,
}

struct Own {
    a: Box,
}

impl Drop for Own {
    fn drop(&mut self) {}
}

fn eat(b: Box) {}

fn whole(p: Pair) {}

fn as_a_whole(p: Pair) {
    eat(p.a);
    whole(p); //! `p.a` has no value here
}

fn borrowed(p: Pair) -> u32 {
    eat(p.a);
    let r = &p; //! `p.a` has no value here
    r.n
}

fn on_one_way(p: Pair, c: bool) {
    if c {
        eat(p.a);
    }

    eat(p.a); //! `p.a` may have been moved before
}

fn in_a_loop(p: Pair) {
    for i in 0..3u32 {
        eat(p.b); //! `p.b` may have been moved before
    }
}

fn after_all(p: Pair) {
    whole(p);
    eat(p.a); //! `p.a` has no value here
}

fn on_loan(p: Pair) -> u32 {
    let r = &p;
    eat(p.b); //! `p.b` cannot be moved, because it is borrowed
    r.n
}

fn with_drop(o: Own) {
    eat(o.a); //! a `Own` cannot be taken apart, as it has a function `drop`
}

fn filled(p: Pair, b: Box) {
    eat(p.a);
    p.a = b; //! this cannot change, because `p` is not mutable
}

fn element(p: [Pair; 2]) {
    eat(p[0].a); //! cannot be moved out of
}

fn taken(p: Pair) {
    let f = || eat(p.a);
    f();
    eat(p.b); //! `p.b` has no value here
}

fn deep(p: Pair) {
    let q = (p, 1u32);
    eat(q.0.a);
    whole(q.0); //! `q.0.a` has no value here
}
