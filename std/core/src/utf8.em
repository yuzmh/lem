// UTF-8, and what texts can do. Positions count bytes.

// The bytes as a text, without a check that they are UTF-8. A text is a slice of bytes with
// another type, so the two words are the same.
fn unchecked(bytes: &[u8]) -> &str {
    let at = bytes as *const u8 as usize;
    let parts = Parts {
        at,
        length: bytes.len(),
    };
    let as_text = &parts as *const Parts as usize as *const &str;
    let held = Held {
        text: #[unsafe(mem)]
        as_text.read(),
        from: bytes,
    };

    held.text
}

#[repr(c)]
struct Parts {
    at: usize,
    length: usize,
}

// Makes the borrow checker see that the text points into the bytes.
struct Held {
    text: &str,
    from: &[u8],
}

// The bytes as a text, if they are UTF-8.
pub fn check(bytes: &[u8]) -> Option<&str> {
    let mut at = 0usize;

    while at < bytes.len() {
        let (_, size) = decode(bytes, at)?;

        at += size;
    }

    Some(unchecked(bytes))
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

    unchecked(&to[0..size])
}

impl str {
    pub const fn isempty(&self) -> bool {
        self.len() == 0
    }

    // Whether a character begins or ends here.
    pub const fn isboundary(&self, at: usize) -> bool {
        at == 0 || at == self.len() || at < self.len() && self.bytes()[at] & 0xc0 != 0x80
    }

    // The part from `from` to before `to`.
    #[pre(from <= to && to <= self.len())]
    pub fn sub(&self, from: usize, to: usize) -> &str {
        assert!(self.isboundary(from) && self.isboundary(to));
        unchecked(&self.bytes()[from..to])
    }

    pub fn chars(&self) -> gen<u32> {
        for (_, c) in self.charindices() {
            yield c;
        }
    }

    // Each character, with the position where it begins.
    pub fn charindices(&self) -> gen<(usize, u32)> {
        let all = self.bytes();
        let mut at = 0usize;

        while at < all.len() {
            // A text is UTF-8, so there is a character here.
            let (c, size) = match decode(all, at) {
                Some(x) => x,
                None => (0xfffd, 1),
            };

            yield (at, c);
            at += size;
        }
    }

    // The position of the first place where `what` is.
    pub fn find(&self, what: &str) -> Option<usize> {
        findfrom(self.bytes(), what.bytes(), 0)
    }

    pub fn rfind(&self, what: &str) -> Option<usize> {
        if what.len() > self.len() {
            return None;
        }

        let mut at = self.len() - what.len() + 1;

        while at > 0 {
            at -= 1;

            if self.bytes()[at..at + what.len()] == *what.bytes() {
                return Some(at);
            }
        }

        None
    }

    pub fn contains(&self, what: &str) -> bool {
        self.find(what).issome()
    }

    pub fn startswith(&self, with: &str) -> bool {
        slice::startswith(self.bytes(), with.bytes())
    }

    pub fn endswith(&self, with: &str) -> bool {
        slice::endswith(self.bytes(), with.bytes())
    }

    // The rest behind `with`, if the text begins with it.
    pub fn stripprefix(&self, with: &str) -> Option<&str> {
        if !self.startswith(with) {
            return None;
        }

        Some(self.sub(with.len(), self.len()))
    }

    pub fn stripsuffix(&self, with: &str) -> Option<&str> {
        if !self.endswith(with) {
            return None;
        }

        Some(self.sub(0, self.len() - with.len()))
    }

    // What is before and behind the first `at`.
    pub fn splitonce(&self, at: &str) -> Option<(&str, &str)> {
        let i = self.find(at)?;

        Some((self.sub(0, i), self.sub(i + at.len(), self.len())))
    }

    // The parts between the separators. There is one more part than separators.
    #[pre(at.len() > 0)]
    pub fn split(&self, at: &str) -> gen<&str> {
        let mut from = 0usize;

        loop {
            let i = match findfrom(self.bytes(), at.bytes(), from) {
                Some(i) => i,
                None => break,
            };

            yield self.sub(from, i);
            from = i + at.len();
        }

        yield self.sub(from, self.len());
    }

    // The lines, without their ends. An end of the last line begins no new one.
    pub fn lines(&self) -> gen<&str> {
        let mut from = 0usize;

        while from < self.len() {
            let end = match findfrom(self.bytes(), "\n".bytes(), from) {
                Some(i) => i,
                None => self.len(),
            };
            let cut = if end > from && self.bytes()[end - 1] == '\r' {
                end - 1
            } else {
                end
            };

            yield self.sub(from, cut);
            from = end + 1;
        }
    }

    // The parts without whitespace of ASCII.
    pub fn words(&self) -> gen<&str> {
        let mut at = 0usize;

        while at < self.len() {
            while at < self.len() && self.bytes()[at].iswhitespace() {
                at += 1;
            }

            let from = at;

            while at < self.len() && !self.bytes()[at].iswhitespace() {
                at += 1;
            }

            if at > from {
                yield self.sub(from, at);
            }
        }
    }

    // Without the whitespace of ASCII at the start.
    pub fn trimstart(&self) -> &str {
        let mut from = 0usize;

        while from < self.len() && self.bytes()[from].iswhitespace() {
            from += 1;
        }

        self.sub(from, self.len())
    }

    pub fn trimend(&self) -> &str {
        let mut to = self.len();

        while to > 0 && self.bytes()[to - 1].iswhitespace() {
            to -= 1;
        }

        self.sub(0, to)
    }

    pub fn trim(&self) -> &str {
        self.trimstart().trimend()
    }

    // Equal, if big and small letters of ASCII are the same.
    pub fn equalfold(&self, other: &str) -> bool {
        if self.len() != other.len() {
            return false;
        }

        for i in 0..self.len() {
            if self.bytes()[i].tolower() != other.bytes()[i].tolower() {
                return false;
            }
        }

        true
    }
}

// The first place from `from` on where `what` is in `all`.
fn findfrom(all: &[u8], what: &[u8], from: usize) -> Option<usize> {
    if what.len() == 0 {
        return Some(from);
    }

    if what.len() > all.len() {
        return None;
    }

    for at in from..all.len() - what.len() + 1 {
        if all[at] == what[0] && all[at..at + what.len()] == *what {
            return Some(at);
        }
    }

    None
}
