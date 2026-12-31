// Between LEM and C: texts with a zero at their end, and results that are -1 for a failure.

use alloc::Str;

extern "C" {
    fn strlen(text: *const u8) -> usize;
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
