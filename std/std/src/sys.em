// What the files for the system share: why C did not do something, and its texts.

use alloc::Str;
use core::{fmt::Write, utf8};

extern "C" {
    fn strerror(code: i32) -> *const u8;
    fn strlen(text: *const u8) -> usize;

    #[when(os == "linux" && abi != "android")]
    #[name("__errno_location")]
    fn place() -> *const i32;

    #[when(apple || os == "freebsd" || os == "dragonfly")]
    #[name("__error")]
    fn place() -> *const i32;

    #[when(!(os == "linux" && abi != "android" || apple || os == "freebsd" || os == "dragonfly"))]
    #[name("__errno")]
    fn place() -> *const i32;
}

// The number that the system has for a reason. It prints as the text of the system.
#[derive(Clone, Copy, Equal)]
pub struct Error(i32);

impl Error {
    pub const MISSING: Error = Error(2);
    // A signal came between, so the same can be tried again.
    pub const AGAIN: Error = Error(4);
    pub const DENIED: Error = Error(13);
    pub const EXISTS: Error = Error(17);
    pub const INVALID: Error = Error(22);

    pub const fn new(code: i32) -> Self {
        Self(code)
    }

    // Why the last function of C failed.
    pub fn last() -> Self {
        #[unsafe(mem, ffi)]
        Self(place().read())
    }

    pub const fn code(&self) -> i32 {
        self.0
    }
}

impl Debug for Error {
    fn debug<W: Write>(&self, to: &mut W) {
        #[unsafe(mem, ffi)]
        to.write(&*copied(strerror(self.0)));
    }
}

// `text` with a zero behind it. One inside would hide the rest from C.
pub fn ended(text: &str) -> Result<Str, Error> {
    if text.bytes().has(&0) {
        return Err(Error::INVALID);
    }

    let mut all = Str::with(text.len() + 1);

    all += text;
    all += "\0";
    Ok(all)
}

// A copy of the text of C at `from`.
#[unsafe(mem)]
pub fn copied(from: *const u8) -> Str {
    #[unsafe(mem, ffi)]
    Str::lossy(__slice(from, strlen(from)))
}

// What a function of C returned, or why it failed if that is below zero.
pub fn checked<T>(result: T) -> Result<T, Error> {
    if result < 0 { Err(Error::last()) } else { Ok(result) }
}

// The same for what works again after a signal.
pub fn again<T, F: fn() -> T>(f: F) -> Result<T, Error> {
    loop {
        let result = checked(f());

        if result.ok() || Error::last() != Error::AGAIN {
            return result;
        }
    }
}
