// Programs: the one that runs, and others that it starts.

// Ends the program with a code, which is 0 if all is well. Nothing is dropped, so what a `File`
// still keeps is not written.
pub use os::proc::exit;

#[when(os != "wasi")]
pub use command::{pipeline, Child, Command, Output};

#[when(os != "wasi")]
pub use os::proc::id;
