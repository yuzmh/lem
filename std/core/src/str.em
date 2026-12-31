// What texts can do. Positions count bytes.

impl str {
    pub const fn empty(&self) -> bool {
        self.len() == 0
    }

    // Whether a character begins or ends here.
    pub const fn boundary(&self, at: usize) -> bool {
        at == 0 || at == self.len() || at < self.len() && self.bytes()[at] & 0xc0 != 0x80
    }

    // The part from `from` to before `to`, which have to be boundaries of characters.
    #[pre(from <= to && to <= self.len())]
    pub fn sub(&self, from: usize, to: usize) -> &str {
        assert!(self.boundary(from) && self.boundary(to));

        #[unsafe(mem)]
        __text(&self.bytes()[from..to])
    }

    pub fn chars(&self) -> impl Iter<u32> {
        for (_, c) in self.indices() {
            yield c;
        }
    }

    // Each character, with the position where it begins.
    pub fn indices(&self) -> impl Iter<(usize, u32)> {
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

    pub fn has(&self, what: &str) -> bool {
        self.find(what).some()
    }

    pub fn starts(&self, with: &str) -> bool {
        self.bytes().starts(with.bytes())
    }

    pub fn ends(&self, with: &str) -> bool {
        self.bytes().ends(with.bytes())
    }

    // The rest behind `with`, if the text begins with it.
    pub fn strip_start(&self, with: &str) -> Option<&str> {
        if !self.starts(with) {
            return None;
        }

        Some(self.sub(with.len(), self.len()))
    }

    pub fn strip_end(&self, with: &str) -> Option<&str> {
        if !self.ends(with) {
            return None;
        }

        Some(self.sub(0, self.len() - with.len()))
    }

    // What is before and behind the first `at`.
    pub fn cut(&self, at: &str) -> Option<(&str, &str)> {
        let i = self.find(at)?;

        Some((self.sub(0, i), self.sub(i + at.len(), self.len())))
    }

    // The parts between the separators. There is one more part than separators.
    #[pre(at.len() > 0)]
    pub fn split(&self, at: &str) -> impl Iter<&str> {
        let mut rest: &str = self;

        while let Some((part, behind)) = rest.cut(at) {
            yield part;
            rest = behind;
        }

        yield rest;
    }

    // The parts without whitespace of ASCII.
    pub fn words(&self) -> impl Iter<&str> {
        let mut at = 0usize;

        while at < self.len() {
            while at < self.len() && self.bytes()[at].space() {
                at += 1;
            }

            let from = at;

            while at < self.len() && !self.bytes()[at].space() {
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

        while from < self.len() && self.bytes()[from].space() {
            from += 1;
        }

        self.sub(from, self.len())
    }

    pub fn trim_end(&self) -> &str {
        let mut to = self.len();

        while to > 0 && self.bytes()[to - 1].space() {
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
