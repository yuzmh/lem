//! Closures that leave their function, and objects with an owner.

use alloc::box::Box;
use alloc::string::String;
use alloc::vec::Vec;

static ENDED: Atomic<u32> = Atomic::new(0);

fn adder(n: u32) -> impl fn(u32) -> u32 {
    |x| x + n
}

fn longer(s: String) -> impl fn(usize) -> usize {
    let f = |x: usize| x + s.len();

    f
}

fn counter() -> impl fn() -> u32 {
    let mut n = 0u32;

    || {
        n += 1;
        n
    }
}

fn always<T: Copy>(x: T) -> impl fn() -> T {
    || x
}

fn pick(up: bool, n: u32) -> Box<dyn fn(u32) -> u32> {
    if up {
        return Box::new(|x| x + n);
    }

    Box::new(|x| x - n)
}

#[test]
fn closures() {
    let f = adder(4);
    let up = pick(true, 2);

    assert!(f(5) == 9 && adder(1)(2) == 3 && always(7u8)() == 7);
    assert!(longer(String::from("abc"))(2) == 5);
    assert!(up(5) == 7 && pick(false, 2)(5) == 3);

    let mut a = counter();
    let mut b = counter();

    a();
    assert!(a() == 2 && b() == 1);
}

fn then(f: Box<dyn fn(u32) -> u32>, n: u32) -> Box<dyn fn(u32) -> u32> {
    Box::new(|x| f(x) + n)
}

fn chain(all: &[u32]) -> Box<dyn fn(u32) -> u32> {
    let mut f: Box<dyn fn(u32) -> u32> = Box::new(|x| x);

    for n in all {
        f = then(f, *n);
    }

    f
}

struct Button {
    name: String,
    click: Box<dyn fn(u32) -> u32>,
}

fn times(x: u32) -> u32 {
    x * 5
}

fn twice(f: &dyn fn(u32) -> u32) -> u32 {
    f(f(1))
}

#[test]
fn stored() {
    let b = Button { name: String::from("ok"), click: Box::new(times) };
    let k = 7u32;

    assert!(chain(&[1, 2, 3])(4) == 10 && (b.click)(3) == 15 && b.name.len() == 2);
    assert!(twice(&|x| x + k) == 15 && twice(&times) == 25 && twice(&*pick(true, 1)) == 3);
}

struct Log(u32);

impl Drop for Log {
    fn drop(&mut self) {
        ENDED.add(self.0, Relaxed);
    }
}

trait Shape {
    fn area(&self) -> u32;
    fn grow(&mut self, by: u32);

    fn scale(&self) -> impl fn(u32) -> u32;
}

struct Square {
    w: u32,
    log: Log,
}

struct Dot;

impl Shape for Square {
    fn area(&self) -> u32 {
        self.w * self.w
    }

    fn grow(&mut self, by: u32) {
        self.w += by;
    }

    fn scale(&self) -> impl fn(u32) -> u32 {
        let w = self.w;

        |x| x * w
    }
}

impl Shape for Dot {
    fn area(&self) -> u32 {
        0
    }

    fn grow(&mut self, by: u32) {}

    fn scale(&self) -> fn(u32) -> u32 {
        times
    }
}

fn shape(w: u32, n: u32) -> impl Shape {
    Square { w, log: Log(n) }
}

fn scaled<T: Shape>(x: &T) -> u32 {
    x.scale()(10)
}

#[test]
fn objects() {
    {
        let mut all = Vec::<Box<dyn Shape>>::new();
        let mut n = 0u32;

        all.push(Box::new(shape(3, 5)));
        all.push(Box::new(Dot));
        all[0].grow(1);

        for x in &all {
            n += x.area();
        }

        assert!(n == 16 && ENDED.load(Relaxed) == 0);
        assert!(__size_val(&*all[1]) == 0 && __align_val(&*all[0]) == 4);
    }

    assert!(ENDED.load(Relaxed) == 5);
    assert!(scaled(&Dot) == 50 && scaled(&shape(3, 0)) == 30);
}

trait Node {
    fn sum(&self) -> u32;
}

struct Tree {
    x: u32,
    kids: Vec<Box<dyn Node>>,
}

impl Node for Tree {
    fn sum(&self) -> u32 {
        let mut n = self.x;

        for k in &self.kids {
            n += k.sum();
        }

        n
    }
}

#[test]
fn nested() {
    let mut kids = Vec::<Box<dyn Node>>::new();
    let one: Option<Box<dyn Node>> = Some(Box::new(Tree { x: 1, kids: Vec::new() }));

    if let Some(x) = one {
        kids.push(x);
    }

    assert!(Tree { x: 4, kids }.sum() == 5);
}

fn counted(n: u32) -> impl Iter<u32> {
    for i in 0..n {
        yield i * 2;
    }
}

fn evens(n: u32) -> impl Iter<u32> {
    counted(n)
}

#[test]
fn generators() {
    let mut n = 0u32;

    for x in evens(4) {
        n += x;
    }

    assert!(n == 12);
}

#[test]
fn sizes() {
    let a = [1u32, 2, 3];
    let s: &[u32] = &a;

    assert!(__size_val(s) == 12 && __size_val("abcd") == 4 && __size_val(&1u16) == 2);
}
