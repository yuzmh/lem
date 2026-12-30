// The cask `alloc`: values whose size is only known while a program runs.
//
// A program that names it has it, and needs no line in `cask.lem`. All memory comes from one
// static with `#[global]`, which the program can replace with its own.

pub use arena::Arena;
pub use boxed::Box;
pub use bump::Bump;
pub use heap::Alloc;
pub use rc::Rc;
pub use string::{format, String};
pub use vec::{list, Vec};
