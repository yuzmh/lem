// How to write a value in another way: `println!(right(x, 8), hex(n))`.

use fmt::Write;

// Counts the characters, and writes none.
struct Count {
    n: usize,
}

impl Write for Count {
    fn write(&mut self, text: &str) {
        for c in text.bytes() {
            // All bytes of a character but its first one begin with the bits 10.
            self.n += (*c & 0xc0 != 0x80) as usize;
        }
    }
}

pub struct Pad<T> {
    value: T,
    width: usize,
    // The spaces before the value, for each two.
    before: usize,
}

// The value with spaces before it, so that it takes `width` characters or more.
pub fn right<T: Debug>(value: T, width: usize) -> Pad<T> {
    Pad { value, width, before: 2 }
}

// The value with spaces behind it.
pub fn left<T: Debug>(value: T, width: usize) -> Pad<T> {
    Pad { value, width, before: 0 }
}

// The value with as many spaces before it as behind it.
pub fn center<T: Debug>(value: T, width: usize) -> Pad<T> {
    Pad { value, width, before: 1 }
}

impl Debug for Pad<T> {
    fn debug<W: Write>(&self, to: &mut W) {
        let mut count = Count { n: 0 };

        self.value.debug(&mut count);

        let all = if self.width > count.n { self.width - count.n } else { 0 };
        let before = all * self.before / 2;

        for _ in 0..before {
            to.write(" ");
        }

        self.value.debug(to);

        for _ in before..all {
            to.write(" ");
        }
    }
}

pub struct Digits {
    value: u128,
    below: bool,
    base: u32,
    least: usize,
}

// The digits of `x` in base 2 to 36, with zeros before them if there are fewer than `least`.
#[pre(base >= 2 && base <= 36)]
pub fn digits<T>(x: T, base: u32, least: usize) -> Digits {
    let below = x < 0;
    let value = x as u128;

    Digits { value: if below { 0 -% value } else { value }, below, base, least }
}

// The digits of `x` in base 16, as they are in memory: -1 as an `i8` is `ff`.
pub fn hex<T>(x: T) -> Digits {
    let unused = 128 - 8 * __size::<T>() as u32;

    Digits { value: x as u128 << unused >> unused, below: false, base: 16, least: 1 }
}

// The same in base 2.
pub fn bin<T>(x: T) -> Digits {
    let mut all = hex(x);

    all.base = 2;
    all
}

impl Debug for Digits {
    fn debug<W: Write>(&self, to: &mut W) {
        let mut text = [48u8; 128];
        let mut n = self.value;
        let mut at = 128usize;
        let base = self.base as u128;

        while at > 0 && (n > 0 || at == 128) {
            at -= 1;
            text[at] = "0123456789abcdefghijklmnopqrstuvwxyz".bytes()[(n % base) as usize];
            n = n / base;
        }

        if self.below {
            to.write("-");
        }

        for _ in 128 - at..self.least {
            to.write("0");
        }

        to.write(#[unsafe(mem)] __text(&text[at..]));
    }
}
