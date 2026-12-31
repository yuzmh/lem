// What texts and bytes of ASCII can do. Positions count bytes.

impl str {
    pub const fn is_empty(&self) -> bool {
        self.len() == 0
    }

    // Whether a character begins or ends here.
    pub const fn is_boundary(&self, at: usize) -> bool {
        at == 0 || at == self.len() || at < self.len() && self.bytes()[at] & 0xc0 != 0x80
    }

    // The part from `from` to before `to`, which have to be boundaries of characters.
    #[pre(from <= to && to <= self.len())]
    pub fn sub(&self, from: usize, to: usize) -> &str {
        assert!(self.is_boundary(from) && self.is_boundary(to));

        #[unsafe(mem)]
        text_of(&self.bytes()[from..to])
    }

    pub fn chars(&self) -> gen<u32> {
        for (_, c) in self.char_indices() {
            yield c;
        }
    }

    // Each character, with the position where it begins.
    pub fn char_indices(&self) -> gen<(usize, u32)> {
        let all = self.bytes();
        let mut at = 0usize;

        while at < all.len() {
            // A text is UTF-8, so there is a character here.
            let (c, size) = match utf8::decode(all, at) {
                Some(x) => x,
                None => (0xfffd, 1),
            };

            yield (at, c);
            at += size;
        }
    }

    // The position of the first place where `what` is.
    pub fn find(&self, what: &str) -> Option<usize> {
        find_from(self.bytes(), what.bytes(), 0)
    }

    pub fn contains(&self, what: &str) -> bool {
        self.find(what).is_some()
    }

    pub fn starts_with(&self, with: &str) -> bool {
        self.bytes().starts_with(with.bytes())
    }

    pub fn ends_with(&self, with: &str) -> bool {
        self.bytes().ends_with(with.bytes())
    }

    // The rest behind `with`, if the text begins with it.
    pub fn strip_prefix(&self, with: &str) -> Option<&str> {
        if !self.starts_with(with) {
            return None;
        }

        Some(self.sub(with.len(), self.len()))
    }

    pub fn strip_suffix(&self, with: &str) -> Option<&str> {
        if !self.ends_with(with) {
            return None;
        }

        Some(self.sub(0, self.len() - with.len()))
    }

    // What is before and behind the first `at`.
    pub fn split_once(&self, at: &str) -> Option<(&str, &str)> {
        let i = self.find(at)?;

        Some((self.sub(0, i), self.sub(i + at.len(), self.len())))
    }

    // The parts between the separators. There is one more part than separators.
    #[pre(at.len() > 0)]
    pub fn split(&self, at: &str) -> gen<&str> {
        let mut from = 0usize;

        loop {
            let i = match find_from(self.bytes(), at.bytes(), from) {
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
            let end = match find_from(self.bytes(), "\n".bytes(), from) {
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
            while at < self.len() && self.bytes()[at].is_whitespace() {
                at += 1;
            }

            let from = at;

            while at < self.len() && !self.bytes()[at].is_whitespace() {
                at += 1;
            }

            if at > from {
                yield self.sub(from, at);
            }
        }
    }

    // Without the whitespace of ASCII at the start.
    pub fn trim_start(&self) -> &str {
        let mut from = 0usize;

        while from < self.len() && self.bytes()[from].is_whitespace() {
            from += 1;
        }

        self.sub(from, self.len())
    }

    pub fn trim_end(&self) -> &str {
        let mut to = self.len();

        while to > 0 && self.bytes()[to - 1].is_whitespace() {
            to -= 1;
        }

        self.sub(0, to)
    }

    pub fn trim(&self) -> &str {
        self.trim_start().trim_end()
    }
}

// The first place from `from` on where `what` is in `all`.
fn find_from(all: &[u8], what: &[u8], from: usize) -> Option<usize> {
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

impl u8 {
    pub const fn is_ascii(self) -> bool {
        self < 128
    }

    pub const fn is_digit(self) -> bool {
        self >= '0' && self <= '9'
    }

    pub const fn is_lower(self) -> bool {
        self >= 'a' && self <= 'z'
    }

    pub const fn is_upper(self) -> bool {
        self >= 'A' && self <= 'Z'
    }

    pub const fn is_alphabetic(self) -> bool {
        self.is_lower() || self.is_upper()
    }

    pub const fn is_alphanumeric(self) -> bool {
        self.is_alphabetic() || self.is_digit()
    }

    // A space, a tab, an end of a line, or a form feed.
    pub const fn is_whitespace(self) -> bool {
        self == ' ' || self >= 9 && self <= 13 && self != 11
    }

    pub const fn to_lower(self) -> u8 {
        if self.is_upper() {
            self + 32
        } else {
            self
        }
    }

    pub const fn to_upper(self) -> u8 {
        if self.is_lower() {
            self - 32
        } else {
            self
        }
    }

    // The value as a digit of a base up to 36.
    pub const fn to_digit(self, base: u32) -> Option<u32> {
        let x = if self.is_digit() {
            (self - '0') as u32
        } else if self.is_alphabetic() {
            (self.to_lower() - 'a') as u32 + 10
        } else {
            return None;
        };

        if x < base {
            Some(x)
        } else {
            None
        }
    }
}
