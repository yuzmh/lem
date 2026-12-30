// How a value is written: in another base, with a number of digits, or in a field of a width.

use big::Big;

// A number in a base from 2 to 36.
pub struct Radix {
    value: u128,
    minus: bool,
    base: u32,
}

impl int {
    #[pre(base >= 2 && base <= 36)]
    pub const fn base(self, base: u32) -> Radix {
        Radix {
            value: self.unsignedabs(),
            minus: self < 0,
            base,
        }
    }

    pub const fn hex(self) -> Radix {
        self.base(16)
    }

    pub const fn octal(self) -> Radix {
        self.base(8)
    }

    pub const fn binary(self) -> Radix {
        self.base(2)
    }
}

impl Debug for Radix {
    fn debug<W: Write>(&self, to: &mut W) {
        let mut text = [0u8; 129];
        let mut at = 129usize;
        let mut left = self.value;

        loop {
            at -= 1;
            text[at] =
                "0123456789abcdefghijklmnopqrstuvwxyz".bytes()[(left % self.base as u128) as usize];
            left = left / self.base as u128;

            if left == 0 || at == 1 {
                break;
            }
        }

        if self.minus {
            at -= 1;
            text[at] = '-';
        }

        to.write(&text[at..129]);
    }
}

// A float with a fixed number of digits behind the point, rounded to the even one in the middle.
pub struct Fixed {
    value: f64,
    places: u32,
}

impl float {
    #[pre(places <= 100)]
    pub const fn fixed(self, places: u32) -> Fixed {
        Fixed {
            value: self as f64,
            places,
        }
    }
}

impl Debug for Fixed {
    fn debug<W: Write>(&self, to: &mut W) {
        if !self.value.isfinite() {
            self.value.debug(to);
            return;
        }

        let all = bits::<u64>(self.value);
        let exponent = (all >> 52) as i32 & 0x7ff;
        let fraction = all & 0xfffffffffffff;
        let mantissa = if exponent == 0 {
            fraction
        } else {
            fraction | 1 << 52
        };
        // The value is `mantissa * 2^power`.
        let power = exponent.max(1) - 1075;
        // Digits from the last one on, with room for a carry in front.
        let mut text = [48u8; 448];
        let mut end = 340usize;
        let places = self.places as usize;
        let mut whole = Big::new(mantissa);
        let mut part = Big::new(0);
        let mut below = 0u32;

        if power >= 0 {
            whole.shiftleft(power as u32);
        } else {
            below = (0 - power) as u32;
            part = Big::new(mantissa);
            whole = Big::new(if below < 64 { mantissa >> below } else { 0 });

            if below < 64 {
                part = Big::new(mantissa & (1u64 << below) - 1);
            }
        }

        let mut start = end;

        loop {
            let mut group = whole.divide(10000000000000000000);

            for _ in 0..19 {
                start -= 1;
                text[start] = '0' + (group % 10) as u8;
                group = group / 10;
            }

            if whole.iszero() {
                break;
            }
        }

        while start < end - 1 && text[start] == '0' {
            start += 1;
        }

        let point = end;

        for _ in 0..places {
            part.muladd(10, 0);
            text[end] = '0' + takeabove(&mut part, below) as u8;
            end += 1;
        }

        // Round with what is left: more than half, or half of an odd digit, goes up.
        if below > 0 {
            part.muladd(2, 0);

            let mut one = Big::new(1);

            one.shiftleft(below);

            let up = part.atleast(&one) && (!same(&part, &one) || text[(end - 1)] & 1 == 1);

            if up {
                let mut i = end - 1;

                while text[i] == '9' && i > start {
                    text[i] = '0';
                    i -= 1;
                }

                if text[i] == '9' {
                    text[i] = '0';
                    start -= 1;
                    text[start] = '1';
                } else {
                    text[i] += 1;
                }
            }
        }

        if all >> 63 != 0 {
            to.write("-".bytes());
        }

        to.write(&text[start..point]);

        if places > 0 {
            to.write(".".bytes());
            to.write(&text[point..end]);
        }
    }
}

fn same(a: &Big, b: &Big) -> bool {
    a.atleast(b) && b.atleast(a)
}

// Takes the bits from `below` on out of `part`, which has at most four of them.
fn takeabove(part: &mut Big, below: u32) -> u64 {
    let mut digit = 0u64;
    let mut weight = 8u64;

    while weight > 0 {
        let mut step = Big::new(weight);

        step.shiftleft(below);

        if part.atleast(&step) {
            part.subtract(&step);
            digit += weight;
        }

        weight = weight >> 1;
    }

    digit
}

// Where a value stands in a field that is wider than it.
pub enum Side {
    Left,
    Right,
    Middle,
    // Zeros between the sign and the digits.
    Zeros,
}

pub struct Field<T> {
    value: T,
    width: usize,
    side: Side,
}

pub const fn left<T>(value: T, width: usize) -> Field<T> {
    Field {
        value,
        width,
        side: Side::Left,
    }
}

pub const fn right<T>(value: T, width: usize) -> Field<T> {
    Field {
        value,
        width,
        side: Side::Right,
    }
}

pub const fn middle<T>(value: T, width: usize) -> Field<T> {
    Field {
        value,
        width,
        side: Side::Middle,
    }
}

pub const fn zeros<T>(value: T, width: usize) -> Field<T> {
    Field {
        value,
        width,
        side: Side::Zeros,
    }
}

// Counts the bytes of a text.
struct Count {
    n: usize,
}

impl Write for Count {
    fn write(&mut self, text: &[u8]) {
        self.n += text.len();
    }
}

// Puts zeros behind a sign at the start.
struct Signed<W> {
    to: &mut W,
    zeros: usize,
    started: bool,
}

impl Write for Signed<W> {
    fn write(&mut self, text: &[u8]) {
        let mut from = 0usize;

        if !self.started && text.len() > 0 {
            self.started = true;

            if text[0] == '-' {
                self.to.write("-".bytes());
                from = 1;
            }

            repeat(self.to, "0", self.zeros);
        }

        self.to.write(&text[from..text.len()]);
    }
}

impl Debug for Field<T> {
    fn debug<W: Write>(&self, to: &mut W) {
        let mut count = Count { n: 0 };

        self.value.debug(&mut count);

        let gap = if count.n < self.width {
            self.width - count.n
        } else {
            0
        };

        match self.side {
            Side::Left => {
                self.value.debug(to);
                repeat(to, " ", gap);
            },
            Side::Right => {
                repeat(to, " ", gap);
                self.value.debug(to);
            },
            Side::Middle => {
                repeat(to, " ", gap / 2);
                self.value.debug(to);
                repeat(to, " ", gap - gap / 2);
            },
            Side::Zeros => {
                let mut signed = Signed {
                    to,
                    zeros: gap,
                    started: false,
                };

                self.value.debug(&mut signed);
            },
        }
    }
}

fn repeat<W: Write>(to: &mut W, text: &str, n: usize) {
    for _ in 0..n {
        to.write(text.bytes());
    }
}
