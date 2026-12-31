// Declarations that are wrong even if nobody uses them.

#[test]
fn takes(x: u32) {} //! this function has no parameters

#[test]
fn returns() -> u32 { //! this function returns nothing
    1
}

#[expose]
fn generic<T>(x: T) {} //! what is exposed has nothing in <>

#[unsafe(f16)] //! this is no unsafe capability
fn capable() {}

#[inv(nothing)] //! there is no `nothing` here
struct Kept {
    a: u32,
}

type Small = u8 where nothing; //! there is no `nothing` here

#[pre(nothing > a)] //! there is no `nothing` here
fn before(a: u32) {}

fn bound<T>(x: T) where T: Kept {} //! this is not a trait

fn unsized(f: fn([u8]) -> u32) {} //! a `[u8]` has no known size

trait Shape {
    fn area(&self) -> u32;
}

struct Dot {}

impl Shape for Dot { //! the function `area` of the trait is missing
}

struct Line {}

impl Shape for Line {
    fn area(&self, x: u32) -> u32 { //! `area` has 1 parameters in the trait `Shape`
        x
    }
}

struct Box {}

impl Shape for Box {
    fn area(&self) -> u32 {
        1
    }

    fn size(&self) -> u32 { //! the trait `Shape` has no function `size`
        1
    }
}

impl Copy for Dot {} //! for this

impl &u32 { //! only named types have functions
    fn a() {}
}

const FIRST: u32 = SECOND; //! the value of `FIRST` needs itself
const SECOND: u32 = FIRST;

struct Wide<N: u128>(u32);

fn wide(x: Wide<1>) {} //! at most 64 bits can be here

extern "C" {
    fn whole(a: [u32; 4]); //! only takes and returns numbers and pointers
}
