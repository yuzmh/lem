// Random numbers.

#![when(unix)]

use sys::{checked, Error};

#[when(!(apple || os == "freebsd" || os == "netbsd" || os == "openbsd" || os == "dragonfly"
    || abi == "android"))]
extern "C" {
    fn getentropy(to: *mut u8, size: usize) -> i32;
}

#[when(apple || os == "freebsd" || os == "netbsd" || os == "openbsd" || os == "dragonfly"
    || abi == "android")]
extern "C" {
    fn arc4random_buf(to: *mut u8, size: usize);
}

// Fills `to` from the generator of the system for secrets.
#[when(!(apple || os == "freebsd" || os == "netbsd" || os == "openbsd" || os == "dragonfly"
    || abi == "android"))]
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

// This one cannot fail.
#[when(apple || os == "freebsd" || os == "netbsd" || os == "openbsd" || os == "dragonfly"
    || abi == "android")]
pub fn random(to: &mut [u8]) -> Result<(), Error> {
    #[unsafe(ffi)]
    arc4random_buf(to as *mut u8, to.len());
    Ok(())
}
