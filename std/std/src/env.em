// What the program got when it began.

use alloc::{Str, Vec};
use sys::{copied, ended};

extern "C" {
    fn getenv(name: *const u8) -> *const u8;

    #[name("exit")]
    fn leave(code: i32) -> never;
}

// The address of the words, which the start of the program sets. In a library for C it stays 0.
#[args, weak]
#[name("__lem_args")]
static ARGS: Atomic<usize> = Atomic::new(0);

// The words of the command line. The first one is the name of the program.
pub fn args() -> Vec<Str> {
    let mut all = Vec::new();
    let mut at = ARGS.load(Relaxed) as *const *const u8;

    #[unsafe(mem)]
    while at as usize != 0 && at.read() as usize != 0 {
        all.push(copied(at.read()));
        at = at.at(1);
    }

    all
}

// A variable of the environment.
pub fn var(name: &str) -> Option<Str> {
    let name = ended(name).value()?;

    #[unsafe(mem, ffi)]
    {
        let value = getenv(name.bytes() as *const u8);

        if value as usize == 0 { None } else { Some(copied(value)) }
    }
}

// Ends the program with a code, which is 0 if all is well. Nothing is dropped.
pub fn exit(code: i32) -> never {
    #[unsafe(ffi)]
    leave(code)
}
