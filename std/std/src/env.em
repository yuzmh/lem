// What the program got when it began, and the variables of its environment.

// `args` is the command line, with the name of the program first. `set` needs `#[unsafe(mem)]`:
// systems like Unix let no thread set a variable while another one reads any, as many functions of
// C do. To give another program a variable, `proc::Command` has `env`.
pub use os::env::{args, home, set, var, vars};
