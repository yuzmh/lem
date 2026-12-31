// The cask `std`: what each program on a system with a library for C has without a `use`. What it
// asks of the system, it asks through the cask `os`.

pub use check::{dbg, differ, same};
pub use float::fixed;
pub use os::Error;
pub use out::{eprint, eprintln, flush, input, print, println};
