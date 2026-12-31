// The cask `os`: what the system does, with the same functions on all systems. A program that
// names one of these modules has it, and no other one is even read.

pub use error::Error;

#[when(unix)]
pub use unix::{env, file, net, proc, rand, term, thread, time};

#[when(os == "windows")]
pub use windows::{env, file, net, proc, rand, term, thread, time};

#[when(os == "wasi")]
pub use wasi::{env, file, proc, rand, term, thread, time};
