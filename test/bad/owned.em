use alloc::box::Box;
use alloc::string::String;
use alloc::vec::Vec;

trait Shape {
    fn area(&self) -> u32;
}

struct Dot;

struct Ref {
    at: &u32,
}

impl Shape for Dot {
    fn area(&self) -> u32 {
        0
    }
}

impl Shape for Ref {
    fn area(&self) -> u32 {
        *self.at
    }
}

fn ended() -> Box<dyn Shape> {
    let x = 3u32;

    Box::new(Ref { at: &x })
} //! `x` cannot end here, because it is borrowed

fn kept(x: &u32) -> Box<dyn Shape> {
    Box::new(Ref { at: x })
}

fn inner() -> u32 {
    let b: Box<dyn Shape>;

    {
        let x = 1u32;

        b = kept(&x);
    } //! `x` cannot end here, because it is borrowed

    b.area()
}

fn changed() -> u32 {
    let mut x = 1u32;
    let b: Box<dyn Shape> = Box::new(Ref { at: &x });

    x = 2; //! `x` cannot change, because it is borrowed
    b.area()
}

fn length(s: &str) -> impl fn() -> usize {
    || s.len()
}

fn text() -> Box<dyn fn() -> usize> {
    let s = String::from("a");
    let t: &str = &s;

    Box::new(|| t.len())
} //! `s` cannot change, because it is borrowed

fn counter() -> Box<dyn fn() -> u32> {
    let mut n = 0u32;

    Box::new(|| { //! this closure changes what it uses
        n += 1;
        n
    })
}

fn once() -> Box<dyn fn() -> String> {
    let s = String::from("a");

    Box::new(|| s) //! or can only be called once
}

fn number() -> Box<dyn Shape> {
    Box::new(3u32) //! `u32` has no impl of the trait `Shape`
}

fn itself(n: u32) -> impl fn() -> u32 { //! depends on itself; write its type
    let f = itself(n);

    || n
}

fn taken(x: impl Shape) {} //! `impl` is only for the result of a function

fn wrong() -> impl Shape { //! `u32` has no impl of the trait `Shape`
    3u32
}

fn two(x: bool) -> impl Shape {
    if x {
        return Dot;
    }

    Ref { at: &4 } //! expected `Dot`, but this is `Ref`
}

fn without() -> impl fn(u32) -> u32; //! `impl` as a result needs a body

fn moved() {
    let b = Box::new(Dot);
    let c: Box<dyn Shape> = b;

    b.area(); //! `b` has no value here
}

fn list(v: Vec<Dot>) {
    let c: Vec<dyn Shape> = v; //! expected `alloc::vec::Vec<dyn Shape>`
}
