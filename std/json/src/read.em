// Reads JSON.

use alloc::{Str, Vec};

// Where a text is wrong, as a number of bytes from its start.
#[derive(Clone, Copy, Debug, Equal)]
pub struct Error {
    pub at: usize,
}

// How deep lists may stand in one another, so that no text can use up the stack.
const DEEP: usize = 200;

pub struct Reader {
    from: &[u8],
    at: usize,
}

impl Reader {
    pub fn new(from: &[u8]) -> Self {
        Self { from, at: 0 }
    }

    fn wrong<T>(&self) -> Result<T, Error> {
        Err(Error { at: self.at })
    }

    // The next byte, or 0 at the end.
    fn next(&self) -> u8 {
        if self.at < self.from.len() { self.from[self.at] } else { 0 }
    }

    // Goes behind spaces, and returns what comes then.
    fn seek(&mut self) -> u8 {
        while self.next() == ' ' || self.next() == '\n' || self.next() == '\t'
            || self.next() == '\r' {
            self.at += 1;
        }

        self.next()
    }

    // Takes `c` if it is next.
    fn take(&mut self, c: u8) -> bool {
        let fits = self.seek() == c;

        self.at += fits as usize;
        fits
    }

    fn want(&mut self, c: u8) -> Result<(), Error> {
        if self.take(c) { Ok(()) } else { self.wrong() }
    }

    pub fn end(&mut self) -> Result<(), Error> {
        self.seek();

        if self.at == self.from.len() { Ok(()) } else { self.wrong() }
    }

    pub fn value(&mut self, depth: usize) -> Result<Json, Error> {
        if depth == DEEP {
            return self.wrong();
        }

        match self.seek() {
            '"' => Ok(Text(self.text()?)),
            '[' => self.list(depth),
            '{' => self.object(depth),
            't' => self.word("true", Bool(true)),
            'f' => self.word("false", Bool(false)),
            'n' => self.word("null", Null),
            _ => self.number(),
        }
    }

    fn word(&mut self, name: &str, value: Json) -> Result<Json, Error> {
        if !self.from[self.at..].starts(name.bytes()) {
            return self.wrong();
        }

        self.at += name.len();
        Ok(value)
    }

    fn list(&mut self, depth: usize) -> Result<Json, Error> {
        let mut all = Vec::new();

        self.at += 1;

        if self.take(']') {
            return Ok(List(all));
        }

        loop {
            all.push(self.value(depth + 1)?);

            if !self.take(',') {
                self.want(']')?;
                return Ok(List(all));
            }
        }
    }

    fn object(&mut self, depth: usize) -> Result<Json, Error> {
        let mut all = Vec::new();

        self.at += 1;

        if self.take('}') {
            return Ok(Object(all));
        }

        loop {
            if self.seek() != '"' {
                return self.wrong();
            }

            let name = self.text()?;

            self.want(':')?;
            all.push((name, self.value(depth + 1)?));

            if !self.take(',') {
                self.want('}')?;
                return Ok(Object(all));
            }
        }
    }

    // Goes behind digits, of which there has to be one.
    fn digits(&mut self) -> Result<(), Error> {
        if !self.next().digit() {
            return self.wrong();
        }

        while self.next().digit() {
            self.at += 1;
        }

        Ok(())
    }

    fn number(&mut self) -> Result<Json, Error> {
        let from = self.at;

        self.at += (self.next() == '-') as usize;

        // No number begins with a zero and another digit.
        if self.next() == '0' {
            self.at += 1;
        } else {
            self.digits()?;
        }

        if self.next() == '.' {
            self.at += 1;
            self.digits()?;
        }

        if self.next() == 'e' || self.next() == 'E' {
            self.at += 1;
            self.at += (self.next() == '-' || self.next() == '+') as usize;
            self.digits()?;
        }

        // Only signs, digits, a point and an `e` are there.
        let text = #[unsafe(mem)] __text(&self.from[from..self.at]);

        match text.parse::<f64>() {
            Some(x) => Ok(Number(x)),
            None => self.wrong(),
        }
    }

    // Four digits in base 16.
    fn unit(&mut self) -> Result<u32, Error> {
        let mut n = 0u32;

        for _ in 0..4 {
            match self.next().val(16) {
                Some(x) => n = n << 4 | x,
                None => return self.wrong(),
            }

            self.at += 1;
        }

        Ok(n)
    }

    fn escaped(&mut self) -> Result<u32, Error> {
        let c = self.next();

        self.at += 1;

        Ok(match c {
            '"' | '\\' | '/' => c as u32,
            'b' => 8,
            'f' => 12,
            'n' => 10,
            'r' => 13,
            't' => 9,
            'u' => {
                let first = self.unit()?;

                if first < 0xd800 || first >= 0xe000 {
                    return Ok(first);
                }

                // Two of them are one character above 0xffff.
                if first >= 0xdc00 || !self.from[self.at..].starts("\\u".bytes()) {
                    return self.wrong();
                }

                self.at += 2;

                let second = self.unit()?;

                if second < 0xdc00 || second >= 0xe000 {
                    return self.wrong();
                }

                0x10000 + ((first - 0xd800) << 10) + (second - 0xdc00)
            },
            _ => {
                self.at -= 1;
                return self.wrong();
            },
        })
    }

    fn text(&mut self) -> Result<Str, Error> {
        let mut all = Str::new();

        self.at += 1;

        let mut from = self.at;

        loop {
            let c = self.next();

            if c < 32 {
                return self.wrong();
            }

            if c == '"' || c == '\\' {
                // What stands between two of these bytes in a text is whole characters.
                all += #[unsafe(mem)] __text(&self.from[from..self.at]);
                self.at += 1;

                if c == '"' {
                    return Ok(all);
                }

                all.push(self.escaped()?);
                from = self.at;
            } else {
                self.at += 1;
            }
        }
    }
}
