// WebAssembly with the interface for systems, whose library for C is much like that of Unix. It
// has no other programs and no sockets.

#![when(os == "wasi")]

use alloc::Str;

extern "C" {
    #[name("__errno_location")]
    pub fn place() -> *const i32;
}

pub const MISSING: i32 = 44;
pub const AGAIN: i32 = 27;
pub const DENIED: i32 = 2;
pub const EXISTS: i32 = 20;
pub const INVALID: i32 = 28;
pub const RANGE: i32 = 68;

extern "C" {
    fn strerror(code: i32) -> *const u8;
}

pub fn message(code: i32) -> Str {
    #[unsafe(mem, ffi)]
    c::copied(strerror(code))
}
