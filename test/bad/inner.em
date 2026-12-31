// What a function stores in one part of a value through another part.

struct Pair {
    to: &mut &u32,
    from: &u32,
}

trait Go {
    fn go(&mut self);
}

impl Go for Pair {
    fn go(&mut self) {
        *self.to = self.from;
    }
}

fn store(p: Pair) {
    *p.to = p.from;
}

fn again(p: &mut Pair) {
    p.go();
}

fn both(to: &mut &u32, from: &u32) {
    store(Pair { to: to, from: from });
}

fn later(p: &mut Pair, from: &u32) {
    p.from = from;
    p.go();
}

fn by_value(first: &u32) {
    let mut r = first;

    {
        let x = 1u32;
        store(Pair { to: &mut r, from: &x });
    } //! `x` cannot end here, because it is borrowed

    println!(*r);
}

fn by_reference(first: &u32) {
    let mut r = first;

    {
        let x = 1u32;
        let mut p = Pair { to: &mut r, from: &x };
        again(&mut p);
    } //! `x` cannot end here, because it is borrowed

    println!(*r);
}

fn by_object(first: &u32) {
    let mut r = first;

    {
        let x = 1u32;
        let mut p = Pair { to: &mut r, from: &x };
        let o: &mut dyn Go = &mut p;
        o.go();
    } //! `x` cannot end here, because it is borrowed

    println!(*r);
}

fn by_pointer(first: &u32) {
    let f: fn(Pair) = store;
    let mut r = first;

    {
        let x = 1u32;
        f(Pair { to: &mut r, from: &x });
    } //! `x` cannot end here, because it is borrowed

    println!(*r);
}

fn in_two_steps(first: &u32) {
    let mut r = first;

    {
        let x = 1u32;
        both(&mut r, &x);
    } //! `x` cannot end here, because it is borrowed

    println!(*r);
}

fn at_last(first: &u32) {
    let mut r = first;

    {
        let x = 1u32;
        let mut p = Pair { to: &mut r, from: first };
        later(&mut p, &x);
    } //! `x` cannot end here, because it is borrowed

    println!(*r);
}

// A value with a reference to itself cannot move.
struct Own {
    n: u32,
    at: Option<&u32>,
}

fn itself(o: &mut Own) {
    o.at = Some(&o.n); //! this stores a reference to `o` in itself
}

struct Hold {
    own: &mut Own,
}

fn held(h: Hold) {
    h.own.at = Some(&h.own.n);
}

fn moved() -> Own {
    let mut o = Own { n: 1, at: None };
    held(Hold { own: &mut o });
    o //! `o` cannot be moved, because it is borrowed
}

fn captured() -> Own {
    let mut o = Own { n: 1, at: None };

    {
        let mut f = || {
            o.at = Some(&o.n);
        };

        f();
    }

    o //! `o` cannot be moved, because it is borrowed
}
