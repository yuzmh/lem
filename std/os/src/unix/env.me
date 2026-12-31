// The environment.

#![when(unix)]

pub use posix::env::{args, home, marked, set, var, vars};

extern "C" {
    #[when(!apple)]
    #[name("environ")]
    static VARS: *const *const u8;

    #[when(apple)]
    fn _NSGetEnviron() -> *mut *const *const u8;
}

// The variable of C that has the environment.
#[when(!apple)]
pub fn environ() -> *mut *const *const u8 {
    #[unsafe(ffi)]
    {
        &VARS as *const *const *const u8 as *mut *const *const u8
    }
}

#[when(apple)]
pub fn environ() -> *mut *const *const u8 {
    #[unsafe(ffi)]
    _NSGetEnviron()
}
