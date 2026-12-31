// WebAssembly with the interface for systems, whose library for C is much like that of Unix. It
// has no other programs and no sockets, so a program that uses `std::proc` or `std::net` is refused.

#![when(os == "wasi")]

use alloc::Str;

// Errors.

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
    sys::copied(strerror(code))
}

// Output.

extern "C" {
    fn fwrite(from: *const u8, size: usize, n: usize, file: *mut u8) -> usize;

    static stdout: *mut u8;
    static stderr: *mut u8;
}

// Sends what was printed. 1 is the output, and 2 is that for errors.
#[inline]
pub fn send(file: u32, text: &[u8]) {
    #[unsafe(ffi)]
    fwrite(text as *const u8, 1, text.len(), if file == 1 { stdout } else { stderr });
}
