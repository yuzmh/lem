// The reasons of systems like Unix. Where they differ, `when` stands before the number or the
// name.

#![when(unix)]

use alloc::Str;

extern "C" {
    #[when(os == "linux" && abi != "android" || os == "hurd" || os == "emscripten")]
    #[name("__errno_location")]
    pub fn place() -> *const i32;

    #[when(apple || os == "freebsd" || os == "dragonfly")]
    #[name("__error")]
    pub fn place() -> *const i32;

    #[when(os == "solaris")]
    #[name("___errno")]
    pub fn place() -> *const i32;

    #[when(abi == "android" || os == "netbsd" || os == "openbsd")]
    #[name("__errno")]
    pub fn place() -> *const i32;
}

pub const MISSING: i32 = 2;
pub const AGAIN: i32 = 4;
pub const DENIED: i32 = 13;
pub const EXISTS: i32 = 17;
pub const INVALID: i32 = 22;
pub const RANGE: i32 = 34;

extern "C" {
    fn strerror(code: i32) -> *const u8;
}

pub fn message(code: i32) -> Str {
    #[unsafe(mem, ffi)]
    c::copied(strerror(code))
}
