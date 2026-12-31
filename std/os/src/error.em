// Why the system could not do something.

use core::fmt::Write;

#[when(unix)]
use unix::error as native;

#[when(os == "windows")]
use windows::error as native;

#[when(os == "wasi")]
use wasi::error as native;

// The number that the system has for a reason. It prints as the text of the system.
#[derive(Clone, Copy, Equal)]
pub struct Error(i32);

impl Error {
    pub const MISSING: Error = Error(native::MISSING);
    // A signal came between, so the same can be tried again.
    pub const AGAIN: Error = Error(native::AGAIN);
    pub const DENIED: Error = Error(native::DENIED);
    pub const EXISTS: Error = Error(native::EXISTS);
    pub const INVALID: Error = Error(native::INVALID);

    pub const fn new(code: i32) -> Self {
        Self(code)
    }

    // Why the last function of C failed.
    pub fn last() -> Self {
        #[unsafe(mem, ffi)]
        Self(native::place().read())
    }

    pub const fn code(&self) -> i32 {
        self.0
    }
}

impl Debug for Error {
    fn debug<W: Write>(&self, to: &mut W) {
        to.write(&*native::message(self.0));
    }
}
