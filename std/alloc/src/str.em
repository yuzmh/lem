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

        // Whole characters are kept as their bytes.
        while at < bytes.len() {
            match utf8::decode(bytes, at) {
                Some((_, size)) => {
                    s.all.extend(&bytes[at..at + size]);
                    at += size;
                },
                None => {
                    s += "\u{fffd}";
                    at += 1;
                },
            }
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

    // Takes the last character.
    pub fn pop(&mut self) -> Option<u32> {
        if self.empty() {
            return None;
        }

        let mut at = self.len() - 1;

        while !self.boundary(at) {
            at -= 1;
        }

        Some(self.remove(at))
    }

    // Puts `text` before the byte `at`, which has to be between two characters.
    pub fn insert(&mut self, at: usize, text: &str) {
        assert!(self.boundary(at));
        self.all.splice(at, at, text.bytes());
    }

    // Takes the character that begins at the byte `at` out.
    pub fn remove(&mut self, at: usize) -> u32 {
        assert!(at < self.len() && self.boundary(at));

        let (c, size) = utf8::decode(&self.all, at).get();

        self.all.drain(at, at + size);
        c
    }

    // Takes the part from `from` to before `to` out, and returns it.
    pub fn drain(&mut self, from: usize, to: usize) -> Str {
        assert!(self.boundary(from) && self.boundary(to));

        Str { all: self.all.drain(from, to) }
    }

    // A copy with `new` in place of each `old`, from the start on. `old` has to have some text.
    #[pre(old.len() > 0)]
    pub fn replace(&self, old: &str, new: &str) -> Str {
        let mut all = Str::with(self.len());
        let mut rest: &str = self;

        while let Some((before, behind)) = rest.cut(old) {
            all += before;
            all += new;
            rest = behind;
        }

        all += rest;
        all
    }

    // The text `n` times, one behind the other.
    pub fn repeat(&self, n: usize) -> Str {
        let mut all = Str::with(heap::bytes(n, self.len()));

        for _ in 0..n {
            all += self;
        }

        all
    }

    // A copy with the letters of ASCII large. Other characters stay as they are.
    pub fn upper(&self) -> Str {
        self.cased(true)
    }

    // The same with them small.
    pub fn lower(&self) -> Str {
        self.cased(false)
    }

    fn cased(&self, large: bool) -> Str {
        let mut all = self.clone();

        for x in &mut all.all {
            *x = if large { x.uc() } else { x.lc() };
        }

        all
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

inside!(Str, str);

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
