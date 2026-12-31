// UTF-8. Positions count bytes.

// The bytes as a text, if they are UTF-8.
pub fn check(bytes: &[u8]) -> Option<&str> {
    let n = bytes.len();
    let mut at = 0usize;

    while at < n {
        if bytes[at] < 0x80 {
            // ASCII is skipped eight bytes at a time.
            while n - at >= 8 && word(bytes, at) & 0x8080808080808080 == 0 {
                at += 8;
            }

            while at < n && bytes[at] < 0x80 {
                at += 1;
            }
        } else {
            at += decode(bytes, at)?.1;
        }
    }

    Some(#[unsafe(mem)] __text(bytes))
}

// The eight bytes from `at` on as a number, the first one the lowest, on all processors. LLVM
// makes one load of it.
#[inline]
pub const fn word(bytes: &[u8], at: usize) -> u64 {
    let b = &bytes[at..at + 8];

    b[0] as u64
        | (b[1] as u64) << 8
        | (b[2] as u64) << 16
        | (b[3] as u64) << 24
        | (b[4] as u64) << 32
        | (b[5] as u64) << 40
        | (b[6] as u64) << 48
        | (b[7] as u64) << 56
}

// The first place from `from` on where the byte `c` is.
pub fn byte(all: &[u8], c: u8, from: usize) -> Option<usize> {
    let ones = 0x0101010101010101u64;
    let mut at = from;

    while at + 8 <= all.len() {
        // A byte that is equal becomes 0, and only from the lowest such one on is a bit set here.
        let x = word(all, at) ^ c as u64 *% ones;
        let found = x -% ones & !x & ones << 7;

        if found != 0 {
            return Some(at + found.ctz() as usize / 8);
        }

        at += 8;
    }

    while at < all.len() {
        if all[at] == c {
            return Some(at);
        }

        at += 1;
    }

    None
}

// The character that begins at `at`, and how many bytes it takes. `None` if the bytes there are
// not a character in UTF-8.
#[pre(at < bytes.len())]
pub const fn decode(bytes: &[u8], at: usize) -> Option<(u32, usize)> {
    let lead = bytes[at] as u32;

    if lead < 0x80 {
        return Some((lead, 1));
    }

    let size = 2 + (lead >= 0xe0) as usize + (lead >= 0xf0) as usize;
    // The smallest character that needs this many bytes.
    let least: u32 = if size == 4 { 0x10000 } else if size == 3 { 0x800 } else { 0x80 };

    if lead < 0xc0 || lead >= 0xf8 || bytes.len() - at < size {
        return None;
    }

    let mut c = lead & (0x7f >> size as u32);

    for i in 1..size {
        let next = bytes[at + i] as u32;

        if next & 0xc0 != 0x80 {
            return None;
        }

        c = c << 6 | next & 0x3f;
    }

    if c < least || c > 0x10ffff || c >= 0xd800 && c < 0xe000 {
        return None;
    }

    Some((c, size))
}

// Writes the character `c` to `to` as UTF-8, and returns it as a text.
#[pre(c <= 0x10ffff && (c < 0xd800 || c >= 0xe000))]
pub fn encode(c: u32, to: &mut [u8; 4]) -> &str {
    let size: usize = if c < 0x80 {
        to[0] = c as u8;
        1
    } else if c < 0x800 {
        to[0] = (0xc0 | c >> 6) as u8;
        to[1] = (0x80 | c & 0x3f) as u8;
        2
    } else if c < 0x10000 {
        to[0] = (0xe0 | c >> 12) as u8;
        to[1] = (0x80 | c >> 6 & 0x3f) as u8;
        to[2] = (0x80 | c & 0x3f) as u8;
        3
    } else {
        to[0] = (0xf0 | c >> 18) as u8;
        to[1] = (0x80 | c >> 12 & 0x3f) as u8;
        to[2] = (0x80 | c >> 6 & 0x3f) as u8;
        to[3] = (0x80 | c & 0x3f) as u8;
        4
    };

    #[unsafe(mem)]
    __text(&to[..size])
}
