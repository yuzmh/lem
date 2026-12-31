// Windows, by its library for C, and by its own functions where that has none. Paths and other
// texts are UTF-16 there.

#![when(os == "windows")]

use alloc::{Str, Vec};
use core::ptr;
use sys::Error;

// Errors.

extern "C" {
    #[name("_errno")]
    pub fn place() -> *const i32;

    fn strerror(code: i32) -> *const u8;
    fn GetLastError() -> u32;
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
fn last() -> Error {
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
fn done(result: i32) -> Result<(), Error> {
    if result == 0 { Err(last()) } else { Ok(()) }
}

pub fn message(code: i32) -> Str {
    if code >= 0 {
        return #[unsafe(mem, ffi)]
        sys::copied(strerror(code));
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

// UTF-16.

// `text` as UTF-16 with a zero behind it. One inside would hide the rest from Windows.
fn wide(text: &str) -> Result<Vec<u16>, Error> {
    let mut all = Vec::with(text.len() + 1);

    for c in text.chars() {
        if c == 0 {
            return Err(Error::INVALID);
        }

        if c < 0x10000 {
            all.push(c as u16);
        } else {
            let x = c - 0x10000;

            all.push(0xd800 + (x >> 10) as u16);
            all.push(0xdc00 + (x & 0x3ff) as u16);
        }
    }

    all.push(0);
    Ok(all)
}

// The text of UTF-16, with a sign in place of each half of a pair that stands alone.
fn from_wide(all: &[u16]) -> Str {
    let mut text = Str::with(all.len());
    let mut i = 0usize;

    while i < all.len() {
        let mut c = all[i] as u32;

        i += 1;

        if c >= 0xd800 && c < 0xe000 {
            if c < 0xdc00 && i < all.len() && all[i] >= 0xdc00 && all[i] < 0xe000 {
                c = 0x10000 + ((c - 0xd800) << 10) + (all[i] as u32 - 0xdc00);
                i += 1;
            } else {
                c = 0xfffd;
            }
        }

        // Only halves of pairs have the numbers that are left out here.
        if c <= 0x10ffff && (c < 0xd800 || c >= 0xe000) {
            text.push(c);
        }
    }

    text
}

// The UTF-16 up to the first zero.
#[unsafe(mem)]
fn until_zero(at: *const u16) -> &[u16] {
    let mut n = 0usize;

    #[unsafe(mem)]
    {
        while *at.at(n) != 0 {
            n += 1;
        }

        __slice(at, n)
    }
}

// Output.

extern "C" {
    fn fwrite(from: *const u8, size: usize, n: usize, file: *mut u8) -> usize;
    fn __acrt_iob_func(file: u32) -> *mut u8;
}

// Sends what was printed. 1 is the output, and 2 is that for errors.
pub fn send(file: u32, text: &[u8]) {
    #[unsafe(ffi)]
    fwrite(text as *const u8, 1, text.len(), __acrt_iob_func(file));
}
