// The reasons of Windows, those of its library for C and those of its own functions.

#![when(os == "windows")]

use alloc::Str;
use core::ptr;
use windows::wide::from_wide;

// Errors.

extern "C" {
    #[name("_errno")]
    pub fn place() -> *const i32;

    fn strerror(code: i32) -> *const u8;
    pub fn GetLastError() -> u32;
    fn FormatMessageW(
        flags: u32,
        from: *const u8,
        code: u32,
        language: u32,
        to: *mut u16,
        room: u32,
        args: *const u8,
    ) -> u32;
}

pub const MISSING: i32 = 2;
pub const AGAIN: i32 = 4;
pub const DENIED: i32 = 13;
pub const EXISTS: i32 = 17;
pub const INVALID: i32 = 22;

// Why the last function of Win32 failed. The usual reasons have the number of C, and others the
// number of Windows below zero.
pub fn last() -> Error {
    let code = #[unsafe(ffi)]
    GetLastError();

    match code {
        2 | 3 | 267 => Error::MISSING,
        5 | 32 => Error::DENIED,
        80 | 183 => Error::EXISTS,
        87 | 123 => Error::INVALID,
        _ => Error::new(0 -% code as i32),
    }
}

// `ok` if a function of Win32 did not return 0.
pub fn done(result: i32) -> Result<(), Error> {
    if result == 0 { Err(last()) } else { Ok(()) }
}

pub fn message(code: i32) -> Str {
    if code >= 0 {
        return #[unsafe(mem, ffi)]
        c::copied(strerror(code));
    }

    let mut to = [0u16; 512];
    let n = #[unsafe(ffi)]
    // `FORMAT_MESSAGE_FROM_SYSTEM` and `FORMAT_MESSAGE_IGNORE_INSERTS`.
    FormatMessageW(
        0x1200,
        ptr::null::<u8>(),
        0 -% code as u32,
        0,
        &mut to as *mut u16,
        512,
        ptr::null::<u8>(),
    );
    let text = from_wide(&to[..n as usize]);

    Str::from(text.trim_end())
}
