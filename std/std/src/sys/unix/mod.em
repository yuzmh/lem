// Systems like Unix. Where they differ, `when` stands before the number or the name.

#![when(unix)]

use alloc::Str;

// Errors.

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
    sys::copied(strerror(code))
}

// Output.

// Sends what was printed. 1 is the output, and 2 is that for errors.
#[when(!(os == "netbsd" || os == "openbsd" || os == "solaris" || os == "aix"))]
extern "C" {
    fn fwrite(from: *const u8, size: usize, n: usize, file: *mut u8) -> usize;

    #[when(apple || os == "freebsd" || os == "dragonfly")]
    #[name("__stdoutp")]
    static stdout: *mut u8;

    #[when(apple || os == "freebsd" || os == "dragonfly")]
    #[name("__stderrp")]
    static stderr: *mut u8;

    #[when(!(apple || os == "freebsd" || os == "dragonfly"))]
    static stdout: *mut u8;

    #[when(!(apple || os == "freebsd" || os == "dragonfly"))]
    static stderr: *mut u8;
}

#[when(!(os == "netbsd" || os == "openbsd" || os == "solaris" || os == "aix"))]
#[inline]
pub fn send(file: u32, text: &[u8]) {
    #[unsafe(ffi)]
    fwrite(text as *const u8, 1, text.len(), if file == 1 { stdout } else { stderr });
}

// These only have macros of C for them.
#[when(os == "netbsd" || os == "openbsd" || os == "solaris" || os == "aix")]
pub fn send(file: u32, text: &[u8]) {
    let _ = file::write(file as i32, text);
}
