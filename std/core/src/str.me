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
        let (all, what) = (self.bytes(), what.bytes());

        if what.len() == 0 {
            return Some(0);
        }

        let mut at = utf8::byte(all, what[0], 0)?;

        while !all[at..].starts(what) {
            at = utf8::byte(all, what[0], at + 1)?;
        }

        Some(at)
    }

    // The position of the last place where `what` is.
    pub fn rfind(&self, what: &str) -> Option<usize> {
        let (all, what) = (self.bytes(), what.bytes());

        if what.len() > all.len() {
            return None;
        }

        let mut at = all.len() - what.len();

        while !all[at..].starts(what) {
            if at == 0 {
                return None;
            }

            at -= 1;
        }

        Some(at)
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
        if self.starts(with) { Some(self.sub(with.len(), self.len())) } else { None }
    }

    pub fn strip_end(&self, with: &str) -> Option<&str> {
        if self.ends(with) { Some(self.sub(0, self.len() - with.len())) } else { None }
    }

    // What is before and behind the first `at`.
    pub fn cut(&self, at: &str) -> Option<(&str, &str)> {
        let i = self.find(at)?;

        Some((self.sub(0, i), self.sub(i + at.len(), self.len())))
    }

    // What is before and behind the last `at`.
    pub fn rcut(&self, at: &str) -> Option<(&str, &str)> {
        let i = self.rfind(at)?;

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

    // The lines, without their ends. An end of the last line begins no new one.
    pub fn lines(&self) -> impl Iter<&str> {
        let mut rest: &str = self;

        while !rest.empty() {
            let (line, next) = rest.cut("\n").or((rest, ""));

            yield line.strip_end("\r").or(line);
            rest = next;
        }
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
