// UTF-8. Positions count bytes.

// The bytes as a text, if they are UTF-8.
pub fn check(bytes: &[u8]) -> Option<&str> {
    let mut at = 0usize;

    while at < bytes.len() {
        let (_, size) = decode(bytes, at)?;

        at += size;
    }

    Some(#[unsafe(mem)] text_of(bytes))
}

// The character that begins at `at`, and how many bytes it takes. `None` if the bytes there are
// not a character in UTF-8.
#[pre(at < bytes.len())]
pub const fn decode(bytes: &[u8], at: usize) -> Option<(u32, usize)> {
    let lead = bytes[at] as u32;

    if lead < 0x80 {
        return Some((lead, 1));
    }

    let size: usize = if lead >= 0xf0 {
        4
    } else if lead >= 0xe0 {
        3
    } else {
        2
    };
    // The smallest character that needs this many bytes.
    let least: u32 = if size == 4 {
        0x10000
    } else if size == 3 {
        0x800
    } else {
        0x80
    };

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
        1
    } else if c < 0x800 {
        2
    } else if c < 0x10000 {
        3
    } else {
        4
    };

    if size == 1 {
        to[0] = c as u8;
    } else {
        let mark = 0xf0u32 << (4 - size) as u32;

        to[0] = (mark | c >> ((size - 1) * 6) as u32 & 0xff) as u8;

        for i in 1..size {
            to[i] = (0x80 | c >> ((size - 1 - i) * 6) as u32 & 0x3f) as u8;
        }
    }

    #[unsafe(mem)]
    text_of(&to[..size])
}
