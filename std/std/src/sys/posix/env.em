// The environment of systems like Unix and of WebAssembly.

#![when(unix || os == "wasi")]

use alloc::{Str, Vec};
use sys::{checked, copied, ended, host::env::environ, Error};

extern "C" {
    fn getenv(name: *const u8) -> *const u8;
    fn setenv(name: *const u8, value: *const u8, over: i32) -> i32;
}

// `at` is where the start of the program has put the words.
pub fn args(at: usize) -> Vec<Str> {
    let mut all = Vec::new();
    let mut at = at as *const *const u8;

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
