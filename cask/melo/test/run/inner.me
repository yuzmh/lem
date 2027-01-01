// Functions that store one part of a value through another part.

use alloc::vec::Vec;

struct Pair {
    to: &mut &u32,
    from: &u32,
}

fn store(p: Pair) {
    *p.to = p.from;
}

fn both(to: &mut &u32, from: &u32) {
    store(Pair { to: to, from: from });
}

#[test]
fn pairs() {
    let (a, b) = (1u32, 2u32);
    let mut r = &a;

    both(&mut r, &b);
    assert!(*r == 2);
}

struct Text {
    pos: usize,
    now: &[u32],
    old: &[u32],
}

impl Text {
    fn next(&mut self) {
        self.old = self.now;
        self.now = &self.now[1..];
        self.pos += 1;
    }
}

fn run(t: &mut Text) {
    let mut f = || t.next();

    f();
    f();
}

#[test]
fn closures() {
    let all = [1u32, 2, 3, 4];
    let mut t = Text { pos: 0, now: &all, old: &all };

    run(&mut t);

    {
        let r = &mut t;
        let mut f = || r.next();

        f();
    }

    assert!(t.pos == 3 && t.old[0] == 3 && t.now[0] == 4);
}

#[test]
fn containers() {
    let x = 5u32;
    let mut all: Vec<&u32> = Vec::new();

    {
        let r = &x;
        let mut f = || all.push(r);

        f();
        f();
    }

    assert!(all.len() == 2 && *all[1] == 5);
}
