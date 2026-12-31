// What the program got when it began.

use alloc::{Str, Vec};
use sys::{copied, ended};

extern "C" {
    fn getenv(name: *const u8) -> *const u8;

    #[name("exit")]
    fn leave(code: i32) -> never;

    #[when(apple)]
    fn _NSGetArgc() -> *const i32;

    #[when(apple)]
    fn _NSGetArgv() -> *const *const *const u8;
}

// The words of the command line. The first one is the name of the program.
#[when(os == "linux")]
pub fn args() -> Vec<Str> {
    let mut all = Vec::new();
    let text = file::read("/proc/self/cmdline").or(Vec::new());
    let mut from = 0usize;

    // Each has a zero at its end.
    for i in 0..text.len() {
        if text[i] == 0 {
            all.push(Str::lossy(&text[from..i]));
            from = i + 1;
        }
    }

    all
}

#[when(apple)]
pub fn args() -> Vec<Str> {
    let mut all = Vec::new();

    #[unsafe(mem, ffi)]
    for i in 0.._NSGetArgc().read() as usize {
        all.push(copied(_NSGetArgv().read().at(i).read()));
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
