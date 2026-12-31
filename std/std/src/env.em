// What the program got when it began, and the variables of its environment.

use alloc::{Str, Vec};
use sys::{host::env as host, Error};

extern "C" {
    #[name("exit")]
    fn leave(code: i32) -> never;
}

// The address of the words, which the start of the program sets. In a library for C it stays 0.
#[args, weak]
#[name("__lem_args")]
static ARGS: Atomic<usize> = Atomic::new(0);

// The words of the command line. The first one is the name of the program.
pub fn args() -> Vec<Str> {
    host::args(ARGS.load(Relaxed))
}

// A variable of the environment.
pub fn var(name: &str) -> Option<Str> {
    host::var(name)
}

// Sets a variable. Systems like Unix do not allow this while another thread reads any of them, as
// many functions of C do: set them before there are threads. For another program, `Command` has
// `env`, which is safe.
#[unsafe(mem)]
pub fn set(name: &str, value: &str) -> Result<(), Error> {
    #[unsafe(mem)]
    host::set(name, value)
}

// All variables with their values.
pub fn vars() -> Vec<(Str, Str)> {
    host::vars()
}

// The folder of the user.
pub fn home() -> Option<Str> {
    host::home()
}

// Ends the program with a code, which is 0 if all is well. Nothing is dropped, so what a `File`
// still keeps is not written.
pub fn exit(code: i32) -> never {
    #[unsafe(ffi)]
    leave(code)
}
