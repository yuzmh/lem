// A text that grows. It derefs to a `str`, so all that texts can do works on it.

use core::{fmt::Write, utf8};
use heap::inside;

pub struct Str {
    all: Vec<u8>,
}

impl Str {
    pub const fn new() -> Self {
        Self { all: Vec::new() }
    }

    // An empty text with room for `cap` bytes.
    pub fn with(cap: usize) -> Self {
        Self {
            all: Vec::with(cap),
        }
    }

    pub fn from(text: &str) -> Self {
        let mut s = Self::with(text.len());

        s += text;
        s
    }

    // The text that these bytes are, if they are UTF-8.
    pub fn check(all: Vec<u8>) -> Option<Self> {
        if utf8::check(&all).none() {
            return None;
        }

        Some(Self { all })
    }

    // The same, with a sign in place of each byte that is wrong.
    pub fn lossy(bytes: &[u8]) -> Self {
        if let Some(text) = utf8::check(bytes) {
            return Self::from(text);
        }

        let mut s = Self::with(bytes.len());
        let mut at = 0usize;

        while at < bytes.len() {
            let (c, size) = utf8::decode(bytes, at).or((0xfffd, 1));

            s.push(c);
            at += size;
        }

        s
    }

    // The texts that `all` gives, one behind the other, with `between` between them.
    pub fn join<G>(all: G, between: &str) -> Self {
        let mut s = Self::new();
        let mut first = true;

        for x in all {
            let part: &str = x;

            if !first {
                s += between;
            }

            s += part;
            first = false;
        }

        s
    }

    // Adds one character.
    #[inline]
    #[pre(c <= 0x10ffff && (c < 0xd800 || c >= 0xe000))]
    pub fn push(&mut self, c: u32) {
        if c < 0x80 {
            self.all.push(c as u8);
        } else {
            let mut to = [0u8; 4];

            *self += utf8::encode(c, &mut to);
        }
    }

    // Cuts the text off behind `n` bytes, which has to be between two characters.
    pub fn trunc(&mut self, n: usize) {
        assert!(n >= self.len() || self.boundary(n));
        self.all.trunc(n);
    }

    pub fn clear(&mut self) {
        self.all.clear();
    }
}

impl Deref for Str {
    #[inline]
    fn deref(&self) -> &str {
        // Only whole characters are added.
        #[unsafe(mem)]
        __text(&self.all)
    }
}

impl AddAssign for Str {
    fn add_assign(&mut self, text: &str) {
        self.all.extend(text.bytes());
    }
}

impl Write for Str {
    fn write(&mut self, text: &str) {
        *self += text;
    }
}

impl Clone for Str {
    fn clone(&self) -> Self {
        Self::from(self)
    }
}

impl Default for Str {
    fn default() -> Self {
        Self::new()
    }
}

inside!(Str);

// All arguments, one behind the other, as a `Str`.
pub macro fmt(all: [Expr]) -> Expr {
    let mut body = quote {};

    for i in 0..all.len() {
        let x = all[i];

        body = quote {
            $body;
            $x.debug(&mut s);
        };
    }

    quote {
        {
            let mut s = Str::new();

            $body;
            s
        }
    }
}
