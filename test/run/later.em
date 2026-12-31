//! Types that only a later use tells.

use alloc::string::String;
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

    v.push(String::from("a"));
    v.push(String::from("b"));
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
            v.push(String::from("x"));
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
        o = Some(String::from("abc"));
    }

    if let Some(s) = o {
        assert!(s.len() == 3);
    } else {
        panic!();
    }

    let q: Result<u8, String> = r;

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
