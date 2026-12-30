// Texts for people.

// Where texts go.
pub trait Write { fn write(&mut self, text: &[u8]); }
pub trait Debug { fn debug<W: Write>(&self, to: &mut W); }

use derive::names;

impl Debug for str {
    fn debug<W: Write>(&self, to: &mut W) { to.write(self.bytes()); }
}

impl Debug for bool {
    fn debug<W: Write>(&self, to: &mut W) {
        to.write(if *self { "true" } else { "false" }.bytes());
    }
}

impl Debug for int {
    fn debug<W: Write>(&self, to: &mut W) {
        let n = bits(*self);

        if *self < 0 {
            to.write("-".bytes());
            digits(to, 0 -% n, 1);
        } else {
            digits(to, n, 1);
        }
    }
}

impl Debug for u128 {
    fn debug<W: Write>(&self, to: &mut W) { wide(to, *self); }
}

impl Debug for i128 {
    fn debug<W: Write>(&self, to: &mut W) {
        let n = bits::<u128>(*self);

        if *self < 0 {
            to.write("-".bytes());
            wide(to, 0 -% n);
        } else {
            wide(to, n);
        }
    }
}

// Writes the shortest text that is this number again.
impl Debug for float {
    fn debug<W: Write>(&self, to: &mut W) {
        let x = *self as f64;
        let mut text = [0u8; 40];
        let at = &mut text as *mut u8;
        let mut n = 0usize;

        for size in 1..18 {
            #[unsafe(mem, ffi)]
            {
                n = snprintf(at, 40, "%.*g\0".bytes() as *const u8, size, x) as usize;

                if strtod(at as *const u8, zero::<*mut *mut u8>()) as Self == *self { break; }
            }
        }

        to.write(&text[0..if n < 40 { n } else { 0 }]);
    }
}

// The address of a pointer.
impl Debug for scalar {
    fn debug<W: Write>(&self, to: &mut W) {
        let mut text = [48u8; 18];
        let mut n = bits(*self);

        text[1] = 'x';

        for i in 0..16 {
            text[17 - i] = "0123456789abcdef".bytes()[(n & 15) as usize];
            n = n >> 4;
        }

        to.write(&text);
    }
}

impl Debug for list {
    fn debug<W: Write>(&self, to: &mut W) {
        let mut isfirst = true;

        to.write("[".bytes());

        for x in self {
            if !isfirst { to.write(", ".bytes()); }

            isfirst = false;
            x.debug(to);
        }

        to.write("]".bytes());
    }
}

extern "C" {
    fn snprintf(to: *mut u8, size: usize, format: *const u8, ...) -> i32;
    fn strtod(from: *const u8, end: *mut *mut u8) -> f64;
}

// Writes `n` with at least `least` digits.
fn digits<W: Write>(to: &mut W, n: u64, least: usize) {
    let mut text = [48u8; 20];
    let mut at = 20usize;
    let mut left = n;

    while at > 0 && (left > 0 || 20 - at < least) {
        at -= 1;
        text[at] = 48 + (left % 10) as u8;
        left = left / 10;
    }

    to.write(&text[at..20]);
}

// Writes `n` in groups of nine digits, without a division of 128 bits.
fn wide<W: Write>(to: &mut W, n: u128) {
    let mut limbs = [0u64; 4];
    let mut groups = [0u64; 5];
    let mut count = 0usize;

    for i in 0..4 { limbs[i] = (n >> (96 - 32 * i as u32) & 0xffffffff) as u64; }

    while count < 5 {
        let mut rest = 0u64;

        for i in 0..4 {
            let x = rest << 32 | limbs[i];

            limbs[i] = x / 1000000000;
            rest = x % 1000000000;
        }

        groups[count] = rest;
        count += 1;

        if limbs[0] | limbs[1] | limbs[2] | limbs[3] == 0 { break; }
    }

    digits(to, groups[count - 1], 1);

    while count > 1 {
        count -= 1;
        digits(to, groups[count - 1], 9);
    }
}

// Returns the code that writes `name { a: 1, b: 2 }`, `name(1, 2)` or `name`.
const fn shown(x: Item, isself: bool) -> Expr {
    let mut all = quote { to.write(${text(x.name())}.bytes()) };
    let isplain = x.count() > 0 && x.field(0).name() == "0";

    for i in 0..x.count() {
        let f = x.field(i);
        let name = f.name();
        let value = if isself { quote { self.${ident(name)} } } else { ident("a", i) };
        let before = if isplain { if i == 0 { "(" } else { ", " } } else if i == 0 { " { " } else { ", " };

        all = quote { { $all; to.write(${text(before)}.bytes()) } };

        if !isplain {
            all = quote { { $all; to.write(${text(name)}.bytes()); to.write(": ".bytes()) } };
        }

        all = quote { { $all; $value.debug(to) } };
    }

    if x.count() > 0 {
        all = quote { { $all; to.write(${text(if isplain { ")" } else { " }" })}.bytes()) } };
    }

    all
}

pub macro Debug(item: Item) -> Items {
    let mut arms = quote {};

    if item.isenum() {
        for i in 0..item.count() {
            let x = item.field(i);
            let name = ident(x.name());

            arms = arms + if x.count() == 0 {
                quote { Self::$name => ${shown(x, false)} }
            } else {
                quote { Self::$name { ${names(x, "a")} } => ${shown(x, false)} }
            };
        }
    }

    let body = if item.isenum() { quote { match self { $arms } } } else { shown(item, true) };

    quote {
        impl Debug for ${item.type()} {
            fn debug<W: Write>(&self, to: &mut W) { $body; }
        }
    }
}
