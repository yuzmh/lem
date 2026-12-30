// Values from texts.

use big::Big;

pub trait Parse {
    fn parse(text: &str) -> Option<Self>;
}

impl str {
    // The value that the whole text stands for.
    pub fn parse<T: Parse>(&self) -> Option<T> {
        T::parse(self)
    }
}

impl Parse for bool {
    fn parse(text: &str) -> Option<bool> {
        if text == "true" {
            Some(true)
        } else if text == "false" {
            Some(false)
        } else {
            None
        }
    }
}

impl Parse for int {
    fn parse(text: &str) -> Option<Self> {
        Self::parsebase(text, 10)
    }
}

impl int {
    // A number with an optional sign, and digits of a base from 2 to 36.
    #[pre(base >= 2 && base <= 36)]
    pub const fn parsebase(text: &str, base: u32) -> Option<Self> {
        let all = text.bytes();
        let mut at = 0usize;
        let minus = all.len() > 0 && all[0] == '-';

        if all.len() > 0 && (all[0] == '-' || all[0] == '+') {
            at = 1;
        }

        if at == all.len() || minus && !Self::signed() {
            return None;
        }

        let mut n: Self = 0;

        for i in at..all.len() {
            let digit = all[i].todigit(base)? as Self;

            n = n.checkedmul(base as Self)?;
            // Below zero there is one number more than above it.
            n = if minus {
                n.checkedsub(digit)?
            } else {
                n.checkedadd(digit)?
            };
        }

        Some(n)
    }
}

impl Parse for f32 {
    fn parse(text: &str) -> Option<f32> {
        let (minus, x) = read(text, 24, -149, 127)?;

        Some(bits::<f32>(x as u32 | (minus as u32) << 31))
    }
}

impl Parse for f64 {
    fn parse(text: &str) -> Option<f64> {
        let (minus, x) = read(text, 53, -1074, 1023)?;

        Some(bits::<f64>(x | (minus as u64) << 63))
    }
}

// A decimal number as far as it matters: digits and a power of ten. `more` says that digits
// after the last one were not zero.
struct Decimal {
    digits: Big,
    count: u32,
    power: i32,
    more: bool,
}

// Reads a float: returns its sign and the bits without it, for a type with `precision` bits,
// whose smallest number is `2^lowest`.
fn read(text: &str, precision: u32, lowest: i32, bias: i32) -> Option<(bool, u64)> {
    let all = text.bytes();
    let mut at = 0usize;
    let minus = all.len() > 0 && all[0] == '-';

    if all.len() > 0 && (all[0] == '-' || all[0] == '+') {
        at = 1;
    }

    let infinity = (bias as u64 * 2 + 1) << (precision - 1);
    let rest = &all[at..all.len()];

    if isword(rest, "inf") || isword(rest, "infinity") {
        return Some((minus, infinity));
    }

    if isword(rest, "nan") {
        return Some((minus, infinity | 1u64 << (precision - 2)));
    }

    let number = decimal(rest)?;

    if number.digits.iszero() {
        return Some((minus, 0));
    }

    // The number is between `10^(size - 1)` and `10^size`.
    let size = number.power.saturatingadd(number.count as i32);

    if size > 310 {
        return Some((minus, infinity));
    }

    if size < -326 {
        return Some((minus, 0));
    }

    Some((minus, nearest(number, precision, lowest, bias)))
}

fn isword(text: &[u8], word: &str) -> bool {
    if text.len() != word.len() {
        return false;
    }

    for i in 0..text.len() {
        if text[i].tolower() != word.bytes()[i] {
            return false;
        }
    }

    true
}

// Digits with an optional point and exponent, and nothing behind them.
fn decimal(text: &[u8]) -> Option<Decimal> {
    let mut number = Decimal {
        digits: Big::new(0),
        count: 0,
        power: 0,
        more: false,
    };
    let mut at = 0usize;
    let mut seen = false;
    let mut point = false;

    while at < text.len() {
        let x = text[at];

        if x == '.' && !point {
            point = true;
        } else if x.isdigit() {
            seen = true;

            // Digits after 780 can only tell that the number is not exactly halfway.
            if number.count >= 780 {
                number.more = number.more || x != '0';
                number.power = number.power.saturatingadd(if point { 0 } else { 1 });
            } else {
                if number.count > 0 || x != '0' {
                    number.digits.muladd(10, (x - '0') as u64);
                    number.count += 1;
                }

                number.power = number.power.saturatingsub(if point { 1 } else { 0 });
            }
        } else {
            break;
        }

        at += 1;
    }

    if !seen {
        return None;
    }

    if at < text.len() {
        if text[at] != 'e' && text[at] != 'E' {
            return None;
        }

        let written = &text[at + 1..text.len()];

        number.power = number.power.saturatingadd(exponent(written)?);
    }

    Some(number)
}

// The number behind `e`. A huge one stays huge.
fn exponent(text: &[u8]) -> Option<i32> {
    let mut at = 0usize;
    let minus = text.len() > 0 && text[0] == '-';

    if text.len() > 0 && (text[0] == '-' || text[0] == '+') {
        at = 1;
    }

    if at == text.len() {
        return None;
    }

    let mut n = 0i32;

    for i in at..text.len() {
        if !text[i].isdigit() {
            return None;
        }

        n = n.saturatingmul(10).saturatingadd((text[i] - '0') as i32);
    }

    Some(if minus { 0 - n } else { n })
}

// The bits of the float that is closest to the number, the even one in the middle.
fn nearest(mut number: Decimal, precision: u32, lowest: i32, bias: i32) -> u64 {
    let top = &mut number.digits;
    let mut bottom = Big::new(1);

    if number.power >= 0 {
        top.scale(number.power as u32);
    } else {
        bottom.scale((0 - number.power) as u32);
    }

    // Choose `shift` so that `top * 2^shift / bottom` has `precision + 1` bits: one to round.
    let mut shift = precision as i32 + 1 + bottom.bitlength() as i32 - top.bitlength() as i32;

    shift = shift.min(1 - lowest);

    if shift >= 0 {
        top.shiftleft(shift as u32);
    } else {
        bottom.shiftleft((0 - shift) as u32);
    }

    let mut quotient = divide(top, &bottom, precision + 2);

    if quotient >> (precision + 1) != 0 {
        // One bit too many: halve.
        let lost = quotient & 1 != 0;

        quotient = quotient >> 1;
        shift -= 1;
        top.muladd(1, lost as u64);
    }

    let half = quotient & 1 != 0;
    let mut mantissa = quotient >> 1;
    let more = number.more || !top.iszero();

    if half && (more || mantissa & 1 == 1) {
        mantissa += 1;
    }

    // The value is `mantissa * 2^(1 - shift)`.
    let mut power = 1 - shift;

    if mantissa >> precision != 0 {
        mantissa = mantissa >> 1;
        power += 1;
    }

    if mantissa >> (precision - 1) == 0 {
        return mantissa;
    }

    let biased = power + precision as i32 - 1 + bias;

    if biased >= bias * 2 + 1 {
        return (bias as u64 * 2 + 1) << (precision - 1);
    }

    (biased as u64) << (precision - 1) | mantissa & (1u64 << (precision - 1)) - 1
}

// Long division, one bit at a time, for a quotient of at most `count` bits. The rest stays in
// `top`.
fn divide(top: &mut Big, bottom: &Big, count: u32) -> u64 {
    let mut quotient = 0u64;
    let mut shifted = bottom.copy();

    shifted.shiftleft(count);

    for _ in 0..count + 1 {
        quotient = quotient << 1;

        if top.atleast(&shifted) {
            top.subtract(&shifted);
            quotient = quotient | 1;
        }

        shifted.shiftright1();
    }

    quotient
}
