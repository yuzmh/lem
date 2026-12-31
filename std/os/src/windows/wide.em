// Paths and other texts are UTF-16 on Windows.

#![when(os == "windows")]

use alloc::{Str, Vec};

// `text` as UTF-16 with a zero behind it. One inside would hide the rest from Windows.
pub fn wide(text: &str) -> Result<Vec<u16>, Error> {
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
pub fn from_wide(all: &[u16]) -> Str {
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
pub fn until_zero(at: *const u16) -> &[u16] {
    let mut n = 0usize;

    #[unsafe(mem)]
    {
        while *at.at(n) != 0 {
            n += 1;
        }

        __slice(at, n)
    }
}
