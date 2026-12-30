// Values from texts.

use mem::bits;
use shortest::{power, product};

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
        Self::parse_base(text, 10)
    }
}

impl int {
    // A number with an optional sign, and digits of a base from 2 to 36.
    #[pre(base >= 2 && base <= 36)]
    pub const fn parse_base(text: &str, base: u32) -> Option<Self> {
        let all = text.bytes();
        let is_signed = (0 as Self) -% 1 < 0;
        let minus = all.len() > 0 && all[0] == '-';
        let mut at = 0usize;

        if all.len() > 0 && (all[0] == '-' || all[0] == '+') {
            at = 1;
        }

        if at == all.len() || minus && !is_signed {
            return None;
        }

        let mut n: Self = 0;

        for i in at..all.len() {
            let digit = all[i].to_digit(base)? as Self;

            n = n.checked_mul(base as Self)?;
            // Below zero there is one number more than above it.
            n = if minus {
                n.checked_sub(digit)?
            } else {
                n.checked_add(digit)?
            };
        }

        Some(n)
    }
}

impl Parse for f32 {
    fn parse(text: &str) -> Option<f32> {
        let (minus, x) = float(text, 23, 8)?;

        Some(bits::<f32>(x as u32 | (minus as u32) << 31))
    }
}

impl Parse for f64 {
    fn parse(text: &str) -> Option<f64> {
        let (minus, x) = float(text, 52, 11)?;

        Some(bits::<f64>(x | (minus as u64) << 63))
    }
}

// The digits of a number: its value is `0.d1 d2 d3 ... * 10^point`. Digits past the last
// place only tell, with `more`, that the number is above what is there.
struct Decimal {
    digits: [u8; 800],
    n: usize,
    point: i32,
    more: bool,
}

// Reads a float: returns its sign, and the bits of the rest for a type with `mantissa` bits of
// fraction and `size` bits of exponent. The result is the closest number, and the even one in
// the middle.
fn float(text: &str, mantissa: u32, size: u32) -> Option<(bool, u64)> {
    let all = text.bytes();
    let minus = all.len() > 0 && all[0] == '-';
    let mut at = 0usize;

    if all.len() > 0 && (all[0] == '-' || all[0] == '+') {
        at = 1;
    }

    let infinity = ((1u64 << size) - 1) << mantissa;
    let rest = &all[at..];

    if is_word(rest, "inf") || is_word(rest, "infinity") {
        return Some((minus, infinity));
    }

    if is_word(rest, "nan") {
        return Some((minus, infinity | 1u64 << (mantissa - 1)));
    }

    let mut number = Decimal {
        digits: [0; 800],
        n: 0,
        point: 0,
        more: false,
    };
    // The first 19 digits.
    let mut short = 0u64;
    let mut seen = false;
    let mut point = false;
    let mut i = 0usize;

    while i < rest.len() {
        let x = rest[i];

        if x == '.' && !point {
            point = true;
        } else if x.is_digit() {
            seen = true;

            if x == '0' && number.n == 0 {
                // A zero before the first digit only moves the point.
                number.point = number.point.saturating_sub(if point { 1 } else { 0 });
            } else {
                if number.n < 800 {
                    number.digits[number.n] = x - '0';
                    number.n += 1;
                } else {
                    number.more = number.more || x != '0';
                }

                number.point = number.point.saturating_add(if point { 0 } else { 1 });

                if number.n <= 19 {
                    short = short *% 10 +% (x - '0') as u64;
                }
            }
        } else {
            break;
        }

        i += 1;
    }

    if !seen {
        return None;
    }

    if i < rest.len() {
        if rest[i] != 'e' && rest[i] != 'E' {
            return None;
        }

        number.point = number.point.saturating_add(exponent(&rest[i + 1..])?);
    }

    if number.n == 0 {
        return Some((minus, 0));
    }

    // What the first 19 digits and a power of ten give. The powers of the table that writes
    // floats cover all that a float can be.
    let power = number.point.saturating_sub(number.n.min(19) as i32);
    let cut = number.n > 19;

    // A short number and a small power are both exact as floats, so one operation rounds the
    // right way.
    if !cut {
        if let Some(x) = exact(short, power, mantissa) {
            return Some((minus, x));
        }
    }

    if power >= -342 && power <= 308 {
        if let Some(x) = close(short, cut, power, mantissa, size) {
            return Some((minus, x));
        }
    }

    Some((minus, nearest(&mut number, mantissa, size)))
}

// The bits of the float that is closest to `digits * 10^ten`, or to a number up to one digit
// above with `cut`. The table has each power of ten as `g` with 126 bits, a little too large,
// so the true value lies between two products. If both round to the same float, it is that
// one; else only all digits can tell.
fn close(digits: u64, cut: bool, ten: i32, mantissa: u32, size: u32) -> Option<u64> {
    let top = if cut { digits +% 1 } else { digits };
    let zeros = top.leading_zeros();
    let (high, low) = power(ten as i64);
    let (g1, g0) = (high >> 1, low | high << 63);
    // The value of a product is `product * 2^scale`.
    let scale = ((ten as i64 *% 913124641741) >> 38) as i32 - 125 - zeros as i32;
    let least = times(digits << zeros, g1, g0, digits << zeros);
    let most = times(top << zeros, g1, g0, 0);
    let x = rounded_bits(least, scale, mantissa, size)?;

    if rounded_bits(most, scale, mantissa, size)? != x {
        return None;
    }

    Some(x)
}

// `w * g - less`, in three words from the highest one down.
fn times(w: u64, g1: u64, g0: u64, less: u64) -> (u64, u64, u64) {
    let (a1, a0) = product(w, g1);
    let (b1, b0) = product(w, g0);
    let p1 = a0 +% b1;
    let p2 = if p1 < a0 { a1 +% 1 } else { a1 };
    let p0 = b0 -% less;

    if b0 >= less {
        (p2, p1, p0)
    } else if p1 != 0 {
        (p2, p1 -% 1, p0)
    } else {
        (p2 -% 1, p1 -% 1, p0)
    }
}

// The float closest to the three words times `2^scale`, or `None` for what is too small to
// decide here.
fn rounded_bits(all: (u64, u64, u64), scale: i32, mantissa: u32, size: u32) -> Option<u64> {
    let (p2, p1, p0) = all;
    let bias = (1i32 << (size - 1)) - 1;
    // The power of two of the highest bit of the value.
    let highest = 191 - p2.leading_zeros() as i32;
    let exponent = highest + scale;

    if exponent > bias {
        return Some(((1u64 << size) - 1) << mantissa);
    }

    // Fewer bits are left below the smallest exponent.
    let lost = (1 - bias - exponent).max(0);
    let drop = highest - mantissa as i32 + lost - 128;

    if drop < 1 || drop > 63 {
        return None;
    }

    let shift = drop as u32;
    let mut kept = p2 >> shift;
    let half = p2 >> (shift - 1) & 1 == 1;
    let more = p2 & (1u64 << (shift - 1)) - 1 != 0 || p1 != 0 || p0 != 0;

    if half && (more || kept & 1 == 1) {
        kept = kept +% 1;
    }

    // The highest bit of `kept` adds one to the exponent, as a carry out of the rounding does.
    let below = if lost > 0 { 0 } else { (exponent + bias - 1) as u64 };

    Some((below << mantissa) +% kept)
}

// The bits of `digits * 10^power`, if both sides are exact in the float.
fn exact(digits: u64, power: i32, mantissa: u32) -> Option<u64> {
    let most = if mantissa == 52 { 22 } else { 10 };

    if digits >> (mantissa + 1) != 0 || power > most || power < -most {
        return None;
    }

    if mantissa == 52 {
        let mut ten = 1.0f64;

        for _ in 0..power.abs() {
            ten = ten * 10.0;
        }

        // By halves, as processors of 32 bits convert no number of 64.
        let whole = (digits >> 32) as u32 as f64 * 4294967296.0 + digits as u32 as f64;
        let x = if power < 0 {
            whole / ten
        } else {
            whole * ten
        };

        return Some(bits::<u64>(x));
    }

    let mut ten = 1.0f32;

    for _ in 0..power.abs() {
        ten = ten * 10.0;
    }

    let x = if power < 0 {
        digits as u32 as f32 / ten
    } else {
        digits as u32 as f32 * ten
    };

    Some(bits::<u32>(x) as u64)
}

fn is_word(text: &[u8], word: &str) -> bool {
    if text.len() != word.len() {
        return false;
    }

    for i in 0..text.len() {
        if text[i].to_lower() != word.bytes()[i] {
            return false;
        }
    }

    true
}

// The number behind `e`. A huge one stays huge.
fn exponent(text: &[u8]) -> Option<i32> {
    let minus = text.len() > 0 && text[0] == '-';
    let mut at = 0usize;

    if text.len() > 0 && (text[0] == '-' || text[0] == '+') {
        at = 1;
    }

    if at == text.len() {
        return None;
    }

    let mut n = 0i32;

    for i in at..text.len() {
        if !text[i].is_digit() {
            return None;
        }

        n = n.saturating_mul(10).saturating_add((text[i] - '0') as i32);
    }

    Some(if minus { 0 - n } else { n })
}

// Halves and doubles the digits until they are between 1/2 and 1, which gives the exponent of
// two, and then takes the bits of the fraction from them.
fn nearest(number: &mut Decimal, mantissa: u32, size: u32) -> u64 {
    // How many times two fit into ten to the power of the index.
    let steps = [1u32, 3, 6, 9, 13, 16, 19, 23, 26];
    let infinity = ((1u64 << size) - 1) << mantissa;
    let lowest = 1 - (1i32 << (size - 1));
    let mut power = 0i32;

    if number.point > 310 {
        return infinity;
    }

    if number.point < -330 {
        return 0;
    }

    while number.point > 0 {
        let k = if number.point < 9 {
            steps[number.point as usize]
        } else {
            27
        };

        halve(number, k);
        power += k as i32;
    }

    while number.point < 0 || number.point == 0 && number.digits[0] < 5 {
        let k = if number.point > -9 {
            steps[(0 - number.point) as usize]
        } else {
            27
        };

        double(number, k);
        power -= k as i32;
    }

    // Now it is between 1/2 and 1, and a float has its fraction between 1 and 2.
    power -= 1;

    // Below the smallest exponent, the digits of the fraction get fewer.
    if power < lowest + 1 {
        let mut k = lowest + 1 - power;

        power += k;

        while k > 0 {
            let step = k.min(60);

            halve(number, step as u32);
            k -= step;
        }
    }

    if power - lowest >= (1i32 << size) - 1 {
        return infinity;
    }

    double(number, mantissa + 1);

    let mut fraction = rounded(number);

    // Rounding up can give one bit too many.
    if fraction == 2u64 << mantissa {
        fraction = fraction >> 1;
        power += 1;

        if power - lowest >= (1i32 << size) - 1 {
            return infinity;
        }
    }

    if fraction & (1u64 << mantissa) == 0 {
        power = lowest;
    }

    fraction & (1u64 << mantissa) - 1 | ((power - lowest) as u64) << mantissa
}

// Divides by `2^k`, with `k` from 1 to 60.
#[pre(k >= 1 && k <= 60)]
fn halve(number: &mut Decimal, k: u32) {
    let mask = (1u64 << k) - 1;
    let mut read = 0usize;
    let mut write = 0usize;
    let mut held = 0u64;

    // Take digits until the first one of the result is not zero.
    while held >> k == 0 {
        if read >= number.n && held == 0 {
            number.n = 0;
            return;
        }

        held = held *% 10;

        if read < number.n {
            held += number.digits[read] as u64;
        }

        read += 1;
    }

    number.point = number.point - read as i32 + 1;

    while read < number.n {
        let next = number.digits[read] as u64;

        number.digits[write] = (held >> k) as u8;
        write += 1;
        held = (held & mask) *% 10 +% next;
        read += 1;
    }

    while held > 0 {
        let digit = (held >> k) as u8;

        held = (held & mask) *% 10;

        if write < 800 {
            number.digits[write] = digit;
            write += 1;
        } else if digit > 0 {
            number.more = true;
        }
    }

    number.n = write;
    trim(number);
}

// Multiplies by `2^k`, with `k` from 1 to 60.
#[pre(k >= 1 && k <= 60)]
fn double(number: &mut Decimal, k: u32) {
    // No fewer digits than there can be more: 1233 / 4096 is the logarithm of 2.
    let more = (k as usize * 1233 >> 12) + 1;
    let mut write = number.n + more;
    let mut read = number.n;
    let mut held = 0u64;

    while read > 0 || held > 0 {
        if read > 0 {
            read -= 1;
            held = held +% ((number.digits[read] as u64) << k);
        }

        write -= 1;

        let digit = (held % 10) as u8;

        held = held / 10;

        if write < 800 {
            number.digits[write] = digit;
        } else if digit > 0 {
            number.more = true;
        }
    }

    // The digits begin at `write`, which is 0 or 1.
    let end = (number.n + more).min(800);

    for i in write..end {
        number.digits[i - write] = number.digits[i];
    }

    number.n = end - write;
    number.point = number.point + more as i32 - write as i32;
    trim(number);
}

fn trim(number: &mut Decimal) {
    while number.n > 0 && number.digits[number.n - 1] == 0 {
        number.n -= 1;
    }

    if number.n == 0 {
        number.point = 0;
    }
}

// The whole part, rounded to the even one in the middle.
fn rounded(number: &Decimal) -> u64 {
    let point = number.point;
    let mut n = 0u64;
    let mut i = 0usize;

    if point > 20 {
        return !0u64;
    }

    while (i as i32) < point {
        n = n *% 10;

        if i < number.n {
            n = n +% number.digits[i] as u64;
        }

        i += 1;
    }

    if point < 0 || i >= number.n {
        return n;
    }

    let next = number.digits[i];
    let is_half = next == 5 && i + 1 == number.n && !number.more;

    if is_half {
        n +% (n & 1)
    } else if next >= 5 {
        n +% 1
    } else {
        n
    }
}
