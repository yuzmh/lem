// Random numbers.

#![when(os == "windows")]

use sys::Error;

extern "C" {
    // `RtlGenRandom`, by the name that the library exports.
    #[name("SystemFunction036")]
    fn generate(to: *mut u8, size: u32) -> u8;
}

pub fn random(to: &mut [u8]) -> Result<(), Error> {
    let mut from = 0usize;

    while from < to.len() {
        let end = from + (to.len() - from).min(1 << 30);
        let part = &mut to[from..end];

        #[unsafe(ffi)]
        if generate(part as *mut u8, part.len() as u32) == 0 {
            return Err(Error::last());
        }

        from = end;
    }

    Ok(())
}
