// A text that grows.

use core::{fmt::Write, utf8};

pub struct String {
    all: Vec<u8>,
}

impl String {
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

        s.add(text);
        s
    }

    // The number of bytes.
    pub const fn len(&self) -> usize {
        self.all.len()
    }

    pub const fn isempty(&self) -> bool {
        self.all.isempty()
    }

    pub fn text(&self) -> &str {
        // Only whole characters are added.
        #[unsafe(mem)]
        text_of(self.all.all())
    }

    pub fn add(&mut self, text: &str) {
        self.all.extend(text.bytes());
    }

    // Adds one character.
    #[pre(c <= 0x10ffff && (c < 0xd800 || c >= 0xe000))]
    pub fn push(&mut self, c: u32) {
        let mut to = [0u8; 4];

        self.add(utf8::encode(c, &mut to));
    }

    // Cuts the text off behind `n` bytes, which has to be between two characters.
    pub fn truncate(&mut self, n: usize) {
        assert!(n >= self.len() || self.text().isboundary(n));
        self.all.truncate(n);
    }

    pub fn clear(&mut self) {
        self.all.clear();
    }
}

// `write!` adds to a text. Bytes that are not UTF-8 end the program.
impl Write for String {
    fn write(&mut self, text: &[u8]) {
        match utf8::check(text) {
            Some(t) => self.add(t),
            None => panic!(),
        }
    }
}

impl Clone for String {
    fn clone(&self) -> Self {
        Self::from(self.text())
    }
}

impl Default for String {
    fn default() -> Self {
        Self::new()
    }
}

impl Equal for String {
    fn equal(&self, other: &Self) -> bool {
        *self.text() == *other.text()
    }
}

impl Order for String {
    fn order(&self, other: &Self) -> Ordering {
        *self.text() <=> *other.text()
    }
}

impl Hash for String {
    fn hash(&self, seed: u64) -> u64 {
        self.text().hash(seed)
    }
}

impl Debug for String {
    fn debug<W: Write>(&self, to: &mut W) {
        self.text().debug(to);
    }
}

// All arguments, one behind the other, as a `String`.
pub macro format(all: [Expr]) -> Expr {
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
            let mut s = String::new();

            $body;
            s
        }
    }
}
