//! Types that only a later use tells.

use alloc::str::Str;
use alloc::vec::Vec;

fn fill(v: &mut Vec<u8>) {
    v.push(9);
}

fn numbers(n: u32) -> Vec<u32> {
    let mut v = Vec::new();

    if n == 0 {
        return v;
    }

    for i in 0..n {
        v.push(i);
    }

    v
}

fn early(x: bool) -> usize {
    let mut v = Vec::new();

    if x {
        return 1;
    }

    v.push(Str::from("a"));
    v.push(Str::from("b"));
    v.len()
}

#[test]
fn methods() {
    let mut v = Vec::new();

    v.push(1u32);
    v.push(2);
    assert!(v.len() == 2 && v[1] == 2);
    assert!(numbers(3).len() == 3 && numbers(0).len() == 0);
    assert!(early(true) == 1 && early(false) == 2);

    let mut plain = Vec::new();

    plain.push(4);
    assert!(plain[0] == 4);
}

#[test]
fn blocks() {
    let mut v = Vec::new();

    for i in 0..3u32 {
        if i == 1 {
            v.push(Str::from("x"));
        }
    }

    assert!(v.len() == 1);
}

#[test]
fn values() {
    let mut v = Vec::new();
    let mut o = None;
    let r = Ok(3u8);

    fill(&mut v);

    if v[0] == 9 {
        o = Some(Str::from("abc"));
    }

    if let Some(s) = o {
        assert!(s.len() == 3);
    } else {
        panic!();
    }

    let q: Result<u8, Str> = r;

    assert!(matches!(q, Ok(3)));
}

struct Counted<T> {
    n: usize,
    last: Option<T>,
}

impl Counted<T> {
    fn new(n: usize) -> Self {
        Self { n, last: None }
    }

    fn set(&mut self, x: T) {
        self.n += 1;
        self.last = Some(x);
    }
}

// The parts are computed where the `let` is.
#[test]
fn order() {
    let mut n = 1usize;
    let mut c = Counted::new(n * 10);

    n = 5;
    c.set(true);
    assert!(c.n == 11 && n == 5 && c.last == Some(true));
}

fn largest(all: &[u32]) -> Option<u32> {
    let mut best = None;

    for x in all {
        match best {
            Some(b) if b >= *x => {}
            _ => best = Some(*x),
        }
    }

    best
}

fn walk(n: u32) -> u32 {
    let mut left = Vec::new();
    let mut all = 0;

    left.push(n);

    while let Some(x) = left.pop() {
        all += x;

        if x > 0 {
            left.push(x - 1);
        }
    }

    all
}

fn before(n: u32) -> u32 {
    let mut seen = Vec::new();
    let mut all = 0;

    for i in 0..n {
        for x in &seen {
            all += x;
        }

        seen.push(i);
    }

    all
}

// The first use that tells the type can come after others.
#[test]
fn after() {
    assert!(largest(&[1, 5, 3]) == Some(5) && largest(&[]) == None);
    assert!(walk(3) == 6 && before(4) == 4);
}

#[test]
fn inside() {
    let mut rows = Vec::new();
    let mut table = [None; 4];
    let mut some = Some(Vec::new());

    rows.push(Vec::new());
    rows[0].push(3u8);
    table[2] = Some(7u32);

    if let Some(v) = &mut some {
        v.push(true);
    }

    assert!(rows[0].len() == 1 && table[2] == Some(7) && some.some());
}

#[test]
fn integers() {
    let x = 5u64;
    let mut v = Vec::new();
    let mut n = 0;
    let mut o = None;

    o = Some(n);

    v.push(0);
    v.push(x);
    n += 1u64;
    assert!(v[1] == x && o == Some(0u64));
}

macro twice(x: Expr) -> Expr {
    quote {
        {
            let mut v = Vec::new();

            v.push($x);
            v.push($x);
            v
        }
    }
}

fn copied<T: Copy>(x: T) -> T {
    let mut v = Vec::new();

    if v.len() > 9 {
        return v[0];
    }

    v.push(x);
    v[0]
}

#[test]
fn closures() {
    let k = 3u32;
    let add = |x| x + k;
    let both = |a, b| add(a) * b;
    let count = |n: u32| {
        let mut v = Vec::new();

        for i in 0..n {
            v.push(i);
        }

        v.len()
    };
    let mut all = Vec::new();

    all.push(|x: u32| x + 1);
    assert!(both(1, 2) == 8 && count(3) == 3 && (all[0])(2) == 3);
    assert!(twice!(1u8).len() == 2 && copied(4u8) == 4);
}

// What a closure does with a parameter also tells its type.
#[test]
fn bodies() {
    let n = 3u32;
    let add = |x| x + n;
    let both = |a, b| add(a) * b;
    let count = |v| v.len();
    let text = "abc";

    assert!(add(5) == 8 && both(1, 2) == 8 && count(text) == 3);
}

#[test]
fn during() {
    let mut a = Vec::new();
    let mut b = Vec::new();
    let mut c = Vec::new();

    while a.len() < 3 {
        a.push(a.len() as u32);
    }

    loop {
        if b.len() == 2 {
            break;
        }

        b.push(true);
    }

    for i in 0..c.len() + 1 {
        c.push(i as u16);
    }

    assert!(a[2] == 2 && b[1] && c.len() == 1);
}

struct Shelf<K> {
    all: Vec<K>,
}

impl Shelf<K> {
    fn new() -> Self {
        Self { all: Vec::new() }
    }

    fn put(&mut self, k: K) {
        self.all.push(k);
    }

    fn each(&self) -> impl Iter<&K> {
        let me: &Shelf<K> = self;

        for k in &me.all {
            yield k;
        }
    }
}

// The type that `put` tells is also that of the object for `each`.
#[test]
fn hidden_results() {
    let mut shelf = Shelf::new();

    shelf.put(4u16);
    shelf.put(5);
    assert!(shelf.each().count() == 2);
}
