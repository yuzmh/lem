// Texts for people: where they go, and how values write themselves.

use derive::names;

pub use buf::Buf;

// Where texts go.
pub trait Write {
    fn write(&mut self, text: &str);
}

pub trait Debug {
    fn debug<W: Write>(&self, to: &mut W);
}

// Returns the code that writes each of `all` to `to`.
const fn each_to(to: Expr, all: &[Expr]) -> Expr {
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

// Writes all arguments, one behind the other, to a `&mut` of a `Write`.
pub macro write(to: Expr, all: [Expr]) -> Expr {
    each_to(to, all)
}

// The same, with an end of the line.
pub macro writeln(to: Expr, all: [Expr]) -> Expr {
    let body = each_to(to, all);

    quote {
        {
            $body;
            "\n".debug($to);
        }
    }
}

impl Debug for str {
    fn debug<W: Write>(&self, to: &mut W) {
        to.write(self);
    }
}

impl Debug for bool {
    fn debug<W: Write>(&self, to: &mut W) {
        to.write(if *self { "true" } else { "false" });
    }
}

impl Debug for int {
    fn debug<W: Write>(&self, to: &mut W) {
        // Below zero, the sign fills all 64 bits.
        let n = *self as u64;
        let mut text = [0u8; 21];
        let below = *self < 0;
        let mut at = digits(&mut text, if below { 0 -% n } else { n });

        if below {
            at -= 1;
            text[at] = '-';
        }

        to.write(#[unsafe(mem)] __text(&text[at..]));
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
            to.write("-");
            wide(to, 0 -% n);
        } else {
            wide(to, n);
        }
    }
}

// The address of a pointer.
impl Debug for scalar {
    fn debug<W: Write>(&self, to: &mut W) {
        let mut text = [48u8; 18];
        let mut n = *self as usize;
        let count = 2 + 2 * __size::<Self>();

        text[1] = 'x';

        for i in 2..count {
            text[count + 1 - i] = "0123456789abcdef".bytes()[n & 15];
            n = n >> 4;
        }

        to.write(#[unsafe(mem)] __text(&text[..count]));
    }
}

// Writes the values of a list or a set, with commas between them.
pub fn listed<W: Write, G>(to: &mut W, open: &str, all: G, close: &str) {
    let mut before = "";

    to.write(open);

    for x in all {
        to.write(before);
        x.debug(to);
        before = ", ";
    }

    to.write(close);
}

impl Debug for list {
    fn debug<W: Write>(&self, to: &mut W) {
        listed(to, "[", self, "]");
    }
}

// Writes the digits of `n` to the end of `text`, and returns where they begin.
pub fn digits(text: &mut [u8; 21], n: u64) -> usize {
    let mut left = n;
    let mut at = 21usize;

    loop {
        at -= 1;
        text[at] = '0' + (left % 10) as u8;
        left = left / 10;

        if left == 0 {
            return at;
        }
    }
}

// Writes `n` in groups of nineteen digits, so that few divisions have 128 bits.
fn wide<W: Write>(to: &mut W, n: u128) {
    if n >> 64 == 0 {
        let mut text = [0u8; 21];
        let at = digits(&mut text, n as u64);

        to.write(#[unsafe(mem)] __text(&text[at..]));
        return;
    }

    let group = 10000000000000000000u128;

    wide(to, n / group);

    // The group has all its nineteen digits, also the zeros at the front.
    let mut text = [48u8; 21];

    digits(&mut text, (n % group) as u64);
    to.write(#[unsafe(mem)] __text(&text[2..]));
}

// Returns the code that writes `name { a: 1, b: 2 }`, `name(1, 2)` or `name`.
const fn shown(x: Item, is_self: bool) -> Expr {
    let is_plain = x.count() > 0 && x.field(0).name() == "0";
    let mut all = quote { () };
    let mut said = text(x.name());

    for i in 0..x.count() {
        let name = x.field(i).name();
        let value = if is_self {
            quote { self.${ident(name)} }
        } else {
            ident("a", i)
        };

        said = text(said.text(), if i > 0 { ", " } else if is_plain { "(" } else { " { " });

        if !is_plain {
            said = text(said.text(), name);
            said = text(said.text(), ": ");
        }

        all = quote {
            {
                $all;
                to.write($said);
                $value.debug(to)
            }
        };
        said = text("");
    }

    if x.count() > 0 {
        said = text(if is_plain { ")" } else { " }" });
    }

    quote {
        {
            $all;
            to.write($said)
        }
    }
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
