// Reads and writes all there is, by the numbers of files that each system has.

use alloc::{Str, Vec};

// Writes all of `bytes`.
pub fn write_all(at: i32, bytes: &[u8]) -> Result<(), Error> {
    let mut n = 0usize;

    while n < bytes.len() {
        n += file::write(at, &bytes[n..])?;
    }

    Ok(())
}

// Adds all that is left in the file to `to`.
pub fn drain(at: i32, to: &mut Vec<u8>) -> Result<(), Error> {
    let mut part = [0u8; 65536];

    loop {
        let n = file::read(at, &mut part)?;

        if n == 0 {
            return Ok(());
        }

        to.extend(&part[..n]);
    }
}
