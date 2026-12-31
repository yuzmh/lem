// What is typed. It is in the cask itself, as `print` is.

use alloc::{Str, Vec};
use sys::Error;

extern "C" {
    fn getchar() -> i32;
}

// The next line of the input without its end, or `None` behind the last one. What was printed is
// sent first, so that a question is there before the answer. The library for C keeps what comes
// behind the line for the next call.
pub fn input() -> Result<Option<Str>, Error> {
    let mut line = Vec::new();

    flush();

    loop {
        let c = #[unsafe(ffi)] getchar();

        if c < 0 && line.empty() {
            return Ok(None);
        }

        if c < 0 || c == 10 {
            break;
        }

        line.push(c as u8);
    }

    if line.last() == Some(&'\r') {
        line.pop();
    }

    match Str::check(line) {
        Some(text) => Ok(Some(text)),
        None => Err(Error::INVALID),
    }
}
