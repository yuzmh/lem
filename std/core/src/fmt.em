// Texts for people: where they go, and how values write themselves.

use derive::names;
use mem::bits;

// Where texts go.
pub trait Write {
    fn write(&mut self, text: &[u8]);
}

pub trait Debug {
    fn debug<W: Write>(&self, to: &mut W);
}

// Writes all arguments, one behind the other, to a `&mut` of a `Write`.
pub macro write(to: Expr, all: [Expr]) -> Expr {
    let mut body = quote { () };

    for i in 0..all.len() {
        let x = all[i];

        body = quote {
            {
                $body;
                $x.debug($to);
            }
        };
    }

    body
}

// The same, with an end of the line.
pub macro writeln(to: Expr, all: [Expr]) -> Expr {
    let mut body = quote { () };

    for i in 0..all.len() {
        let x = all[i];

        body = quote {
            {
                $body;
                $x.debug($to);
            }
        };
    }

    quote {
        {
            $body;
            "\n".debug($to);
        }
    }
}

// A text of up to `N` bytes on the stack. What does not fit is cut off.
pub struct Buffer<N: usize> {
    all: [u8; N],
    n: usize,
    cut: bool,
}

impl Buffer<N> {
    pub const fn new() -> Self {
        Self {
            all: [0; N],
            n: 0,
            cut: false,
        }
    }

    pub const fn bytes(&self) -> &[u8] {
        &self.all[..self.n]
    }

    // The text up to the last whole character.
    pub fn text(&self) -> &str {
        let mut end = self.n;

        loop {
            match utf8::check(&self.all[..end]) {
                Some(t) => return t,
                None => end -= 1,
            }
        }
    }

    pub const fn is_cut(&self) -> bool {
        self.cut
    }

    pub const fn clear(&mut self) {
        self.n = 0;
        self.cut = false;
    }
}

impl Write for Buffer<N> {
    fn write(&mut self, text: &[u8]) {
        for x in text {
            if self.n >= N {
                self.cut = true;
                return;
            }

            self.all[self.n] = *x;
            self.n += 1;
        }
    }
}

impl Debug for str {
    fn debug<W: Write>(&self, to: &mut W) {
        to.write(self.bytes());
    }
}

impl Debug for bool {
    fn debug<W: Write>(&self, to: &mut W) {
        to.write(if *self { "true" } else { "false" }.bytes());
    }
}

impl Debug for int {
    fn debug<W: Write>(&self, to: &mut W) {
        // Below zero, the sign fills all 64 bits.
        let n = *self as u64;

        if *self < 0 {
            to.write("-".bytes());
            whole(to, 0 -% n);
        } else {
            whole(to, n);
        }
    }
}

impl Debug for u128 {
    fn debug<W: Write>(&self, to: &mut W) {
        wide(to, *self);
    }
}

impl Debug for i128 {
    fn debug<W: Write>(&self, to: &mut W) {
        let n = *self as u128;

        if *self < 0 {
            to.write("-".bytes());
            wide(to, 0 -% n);
        } else {
            wide(to, n);
        }
    }
}

// Floats give the shortest text that reads back as the same number.
impl Debug for f32 {
    fn debug<W: Write>(&self, to: &mut W) {
        let x = bits::<u32>(*self);
        let mut text = [0u8; 32];
        let n = shortest::write(
            x as u64 & 0x7fffff,
            x >> 23 & 0xff,
            x >> 31 != 0,
            23,
            &mut text,
        );

        to.write(&text[..n]);
    }
}

impl Debug for f64 {
    fn debug<W: Write>(&self, to: &mut W) {
        let x = bits::<u64>(*self);
        let mut text = [0u8; 32];
        let exponent = (x >> 52) as u32 & 0x7ff;
        let n = shortest::write(x & 0xfffffffffffff, exponent, x >> 63 != 0, 52, &mut text);

        to.write(&text[..n]);
    }
}

// The other floats are written as an `f64`.
impl Debug for float {
    fn debug<W: Write>(&self, to: &mut W) {
        (*self as f64).debug(to);
    }
}

// The address of a pointer.
impl Debug for scalar {
    fn debug<W: Write>(&self, to: &mut W) {
        let mut text = [48u8; 18];
        let mut n = *self as usize;
        let digits = 2 + 2 * size_of::<Self>();

        text[1] = 'x';

        for i in 2..digits {
            text[digits + 1 - i] = "0123456789abcdef".bytes()[(n & 15) as usize];
            n = n >> 4;
        }

        to.write(&text[..digits]);
    }
}

impl Debug for list {
    fn debug<W: Write>(&self, to: &mut W) {
        let mut is_first = true;

        to.write("[".bytes());

        for x in self {
            if !is_first {
                to.write(", ".bytes());
            }

            is_first = false;
            x.debug(to);
        }

        to.write("]".bytes());
    }
}

// The digits of all numbers below 100, in pairs.
static PAIRS: [u8; 200] = pairs();

const fn pairs() -> [u8; 200] {
    let mut all = [0u8; 200];

    for i in 0..100usize {
        all[2 * i] = '0' + (i / 10) as u8;
        all[2 * i + 1] = '0' + (i % 10) as u8;
    }

    all
}

// Puts the digits of `n` at the end of `text`, and returns where they begin.
pub const fn decimal(n: u64, text: &mut [u8; 20]) -> usize {
    let mut left = n;
    let mut at = 20usize;

    while left >= 100 {
        let pair = (left % 100) as usize;

        left = left / 100;
        at -= 2;
        text[at] = PAIRS[pair * 2];
        text[at + 1] = PAIRS[pair * 2 + 1];
    }

    if left >= 10 {
        at -= 2;
        text[at] = PAIRS[left as usize * 2];
        text[at + 1] = PAIRS[left as usize * 2 + 1];
    } else {
        at -= 1;
        text[at] = '0' + left as u8;
    }

    at
}

fn whole<W: Write>(to: &mut W, n: u64) {
    let mut text = [0u8; 20];
    let at = decimal(n, &mut text);

    to.write(&text[at..20]);
}

// Writes `n` in groups of nineteen digits, so that few divisions have 128 bits.
fn wide<W: Write>(to: &mut W, n: u128) {
    if n >> 64 == 0 {
        whole(to, n as u64);
        return;
    }

    let group = 10000000000000000000u128;

    wide(to, n / group);

    let mut text = [0u8; 20];
    let at = decimal((n % group) as u64, &mut text);

    to.write(&"0000000000000000000".bytes()[..at - 1]);
    to.write(&text[at..20]);
}

// Returns the code that writes `name { a: 1, b: 2 }`, `name(1, 2)` or `name`.
const fn shown(x: Item, is_self: bool) -> Expr {
    let mut all = quote { to.write(${text(x.name())}.bytes()) };
    let is_plain = x.count() > 0 && x.field(0).name() == "0";

    for i in 0..x.count() {
        let f = x.field(i);
        let name = f.name();
        let value = if is_self {
            quote { self.${ident(name)} }
        } else {
            ident("a", i)
        };
        let before = if is_plain {
            if i == 0 {
                "("
            } else {
                ", "
            }
        } else if i == 0 {
            " { "
        } else {
            ", "
        };

        all = quote {
            {
                $all;
                to.write(${text(before)}.bytes())
            }
        };

        if !is_plain {
            all = quote {
                {
                    $all;
                    to.write(${text(name)}.bytes());
                    to.write(": ".bytes())
                }
            };
        }

        all = quote {
            {
                $all;
                $value.debug(to)
            }
        };
    }

    if x.count() > 0 {
        all = quote {
            {
                $all;
                to.write(${text(if is_plain { ")" } else { " }" })}.bytes())
            }
        };
    }

    all
}

pub macro Debug(item: Item) -> Items {
    let mut arms = quote {};

    if item.isenum() {
        for i in 0..item.count() {
            let x = item.field(i);
            let name = ident(x.name());

            arms = arms
                + if x.count() == 0 {
                    quote { Self::$name => ${shown(x, false)} }
                } else {
                    quote { Self::$name { ${names(x, "a")} } => ${shown(x, false)} }
                };
        }
    }

    let body = if item.isenum() {
        quote {
            match self {
                $arms
            }
        }
    } else {
        shown(item, true)
    };

    quote {
        impl Debug for ${item.type()} {
            fn debug<W: Write>(&self, to: &mut W) {
                $body;
            }
        }
    }
}
