// What is wrong with the values of a macro is so where it is called.

use alloc::Str;

struct Pair<T> { x: T }

impl Pair<u8> {} //! a new name is expected here

fn eat(s: Str) {}

fn main() {
    let s = Str::from("x");

    eat(s);
    println!(s); //! `s` has no value here
}

fn stops() {
    panic!("a ", 3); //! takes one text at most
}
