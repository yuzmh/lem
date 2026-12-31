// The cask `alloc`: values whose size is only known while a program runs.
//
// A program that names it has it, and needs no line in `cask.lem`. All memory comes from one
// static with `#[global]`, which the program can replace with its own.

pub use arc::Arc;
pub use arena::Arena;
pub use bits::Bits;
pub use box::Box;
pub use deque::Deque;
pub use free::Heap;
pub use heap::Alloc;
pub use map::Map;
pub use priority::Priority;
pub use rc::{Rc, Weak};
pub use set::Set;
pub use str::{fmt, Str};
pub use tree::Tree;
pub use vec::Vec;

#[when(libc)]
pub use libc::Libc;

// A `Vec` with these values: `vec!(1, 2, 3)`.
pub macro vec(all: [Expr]) -> Expr {
    if all.len() == 0 {
        return quote { Vec::new() };
    }

    let mut values = quote {};

    for i in 0..all.len() {
        values = values + all[i];
    }

    quote { Vec::of([$values]) }
}
