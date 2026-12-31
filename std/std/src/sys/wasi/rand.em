// Random numbers.

#![when(os == "wasi")]

use sys::{checked, Error};

extern "C" {
    fn getentropy(to: *mut u8, size: usize) -> i32;
}

pub fn random(to: &mut [u8]) -> Result<(), Error> {
    let mut from = 0usize;

    // The system gives up to 256 bytes at once.
    while from < to.len() {
        let end = (from + 256).min(to.len());
        let part = &mut to[from..end];

        #[unsafe(ffi)]
        if getentropy(part as *mut u8, part.len()) != 0 {
            return Err(Error::last());
        }

        from = end;
    }

    Ok(())
}
