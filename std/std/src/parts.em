// Texts in parts.

#[when(libc)]
extern "C" {
    fn memchr(at: *const u8, byte: i32, size: usize) -> *const u8;
}

impl str {
    // What is before and behind the first `at`.
    pub fn split_once(&self, at: &str) -> Option<(&str, &str)> {
        let i = self.find(at)?;

        Some((self.sub(0, i), self.sub(i + at.len(), self.len())))
    }

    // The parts between the separators. There is one more part than separators.
    #[pre(at.len() > 0)]
    pub fn split(&self, at: &str) -> impl Iter<&str> {
        let mut rest: &str = self;

        while let Some((part, behind)) = rest.split_once(at) {
            yield part;
            rest = behind;
        }

        yield rest;
    }

    // The lines, without their ends. An end of the last line begins no new one.
    pub fn lines(&self) -> impl Iter<&str> {
        let mut from = 0usize;

        while from < self.len() {
            let rest = &self.bytes()[from..];
            let found = #[unsafe(ffi)]
            memchr(rest as *const u8, '\n', rest.len());
            let end = if found as usize == 0 {
                self.len()
            } else {
                from + (found as usize - rest as *const u8 as usize)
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
    pub fn words(&self) -> impl Iter<&str> {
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
}
