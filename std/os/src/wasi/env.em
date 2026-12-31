// The environment.

#![when(os == "wasi")]

pub use posix::env::{args, home, marked, set, var, vars};

extern "C" {
    #[name("environ")]
    static VARS: *const *const u8;
}

pub fn environ() -> *const *const *const u8 {
    #[unsafe(ffi)]
    let at = &VARS as *const *const *const u8;

    at
}
