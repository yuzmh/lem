// The environment and the arguments of systems like Unix and of WebAssembly.

#![when(unix || os == "wasi")]

use alloc::{Str, Vec};
use c::{checked, copied, ended};

#[when(unix)]
use unix::env::environ;

#[when(os == "wasi")]
use wasi::env::environ;

extern "C" {
    fn getenv(name: *const u8) -> *const u8;
    fn setenv(name: *const u8, value: *const u8, over: i32) -> i32;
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

pub fn var(name: &str) -> Option<Str> {
    let name = ended(name).value()?;

    #[unsafe(mem, ffi)]
    {
        let value = getenv(name.bytes() as *const u8);

        if value as usize == 0 { None } else { Some(copied(value)) }
    }
}

#[unsafe(mem)]
pub fn set(name: &str, value: &str) -> Result<(), Error> {
    let name = ended(name)?;
    let value = ended(value)?;

    checked(
        #[unsafe(ffi)]
        setenv(name.bytes() as *const u8, value.bytes() as *const u8, 1),
    )?;
    Ok(())
}

pub fn vars() -> Vec<(Str, Str)> {
    let mut all = Vec::new();
    let mut at = #[unsafe(mem, ffi)] environ().read();

    #[unsafe(mem)]
    while at as usize != 0 && at.read() as usize != 0 {
        let both = copied(at.read());

        if let Some(i) = both.bytes().find(&'=') {
            all.push((Str::from(both.sub(0, i)), Str::from(both.sub(i + 1, both.len()))));
        }

        at = at.at(1);
    }

    all
}

pub fn home() -> Option<Str> {
    var("HOME")
}

// Whether the variable is there and not empty, without a copy of it.
pub fn marked(name: &str) -> bool {
    let name = match ended(name) {
        Ok(name) => name,
        Err(_) => return false,
    };

    #[unsafe(mem, ffi)]
    {
        let value = getenv(name.bytes() as *const u8);

        value as usize != 0 && *value != 0
    }
}
