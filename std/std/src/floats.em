// Floats as texts, and from texts, by the library for C.

use core::{fmt::Write, ptr};

#[when(libc)]
extern "C" {
    fn snprintf(to: *mut u8, size: usize, format: *const u8, ...) -> i32;
    fn strtod(from: *const u8, end: *mut *mut u8) -> f64;
    fn strtof(from: *const u8, end: *mut *mut u8) -> f32;
}

// Writes the shortest text that reads back as `x`, which is an `f32` if `single`: without an
// exponent from 0.0001 to below 1e21.
fn shortest<W: Write>(to: &mut W, x: f64, single: bool) {
    if !x.finite() {
        to.write(if x.nan() { "nan" } else if x < 0.0 { "-inf" } else { "inf" });
        return;
    }

    // Below the smallest normal number, fewer digits can be enough. Above it, a text of up to
    // 6 digits of an `f32`, or 15 of an `f64`, comes back with the zeros behind it.
    let small = x.abs() < if single { 1.1754943508222875e-38 } else { 2.2250738585072014e-308 };
    let mut n = if small { 0i32 } else if single { 5 } else { 14 };
    // `-d.ddde+XX` and a zero.
    let mut all = [0u8; 32];

    loop {
        let at = &all as *const u8;
        let same = #[unsafe(ffi)]
        {
            snprintf(&mut all as *mut u8, 32, "%.*e\0" as *const u8, n, x);

            if single {
                strtof(at, ptr::null_mut::<*mut u8>()) as f64 == x
            } else {
                strtod(at, ptr::null_mut::<*mut u8>()) == x
            }
        };

        if same || n == 16 {
            break;
        }

        n += 1;
    }

    // Take the digits without the zeros at their end, and the exponent.
    let mut digits = [0u8; 20];
    let mut count = 0usize;
    let mut at = (all[0] == '-') as usize;

    while all[at] != 'e' {
        if all[at].digit() {
            digits[count] = all[at];
            count += 1;
        }

        at += 1;
    }

    while count > 1 && digits[count - 1] == '0' {
        count -= 1;
    }

    let e = at;
    let mut first = 0i32;

    at += 2;

    while all[at] != 0 {
        first = first * 10 + (all[at] - '0') as i32;
        at += 1;
    }

    if all[e + 1] == '-' {
        first = 0 - first;
    }

    // With an exponent, the point is behind the first digit.
    let exponent = first < -4 || first >= 21;
    let point = if exponent { 0 } else { first };
    let mut out = [0u8; 48];
    let mut size = 0usize;

    if all[0] == '-' {
        out[0] = '-';
        size = 1;
    }

    // The digit `i` is the one of `10^(point - i)`, so there are zeros around those that count.
    for i in point.min(0)..(count as i32).max(point + 1) {
        if i == point + 1 {
            out[size] = '.';
            size += 1;
        }

        out[size] = if i >= 0 && i < count as i32 { digits[i as usize] } else { '0' };
        size += 1;
    }

    if exponent {
        for i in e..at {
            out[size] = all[i];
            size += 1;
        }
    }

    #[unsafe(mem)]
    to.write(__text(&out[..size]));
}

impl Debug for f32 {
    fn debug<W: Write>(&self, to: &mut W) {
        shortest(to, *self as f64, true);
    }
}

// An `f16` is exact as an `f64`. An `f80` or `f128` is rounded to one first.
impl Debug for float {
    fn debug<W: Write>(&self, to: &mut W) {
        shortest(to, *self as f64, false);
    }
}

pub struct Fixed {
    value: f64,
    digits: i32,
}

// The float with so many digits behind the point: `fixed(2.0 / 3.0, 2)` is `0.67`.
#[pre(digits <= 60)]
pub fn fixed<T>(x: T, digits: u32) -> Fixed {
    Fixed { value: x as f64, digits: digits as i32 }
}

impl Debug for Fixed {
    fn debug<W: Write>(&self, to: &mut W) {
        // The largest number has 309 digits before the point.
        let mut all = [0u8; 384];
        let n = #[unsafe(ffi)]
        snprintf(&mut all as *mut u8, 384, "%.*f\0" as *const u8, self.digits, self.value);

        to.write(#[unsafe(mem)] __text(&all[..n as usize]));
    }
}

// Longest text for C: no digit after the 768th changes which float is the closest one.
const LONG: usize = 800;

fn is_word(text: &[u8], word: &str) -> bool {
    if text.len() != word.len() {
        return false;
    }

    for i in 0..text.len() {
        if text[i].lc() != word.bytes()[i] {
            return false;
        }
    }

    true
}

// Checks the syntax of `text`, and writes it for C: without a point, so that the locale of C
// does not matter, and with no more digits than count.
fn for_c(text: &str, to: &mut [u8; LONG]) -> Option<()> {
    let all = text.bytes();
    let mut at = 0usize;
    let mut n = 0usize;

    if all.len() > 0 && (all[0] == '-' || all[0] == '+') {
        to[0] = all[0];
        at = 1;
        n = 1;
    }

    let rest = &all[at..];

    if is_word(rest, "inf") || is_word(rest, "infinity") || is_word(rest, "nan") {
        to[n..n + rest.len()].set(rest);
        to[n + rest.len()] = 0;
        return Some(());
    }

    // The power of ten of the last digit that is kept.
    let mut power = 0i32;
    let mut kept = 0usize;
    let mut point = false;
    let mut seen = false;
    let mut more = false;

    while at < all.len() {
        let x = all[at];

        if x == '.' && !point {
            point = true;
        } else if x.digit() {
            seen = true;

            if kept < 780 && (kept > 0 || x != '0') {
                to[n] = x;
                n += 1;
                kept += 1;
                power = __sub_sat(power, if point { 1 } else { 0 });
            } else if kept == 0 {
                power = __sub_sat(power, if point { 1 } else { 0 });
            } else {
                more = more || x != '0';
                power = __add_sat(power, if point { 0 } else { 1 });
            }
        } else {
            break;
        }

        at += 1;
    }

    if !seen {
        return None;
    }

    if at < all.len() {
        if all[at] != 'e' && all[at] != 'E' {
            return None;
        }

        let e = &all[at + 1..];
        let signed = e.len() > 0 && (e[0] == '-' || e[0] == '+');
        let first: usize = if signed { 1 } else { 0 };
        let mut size = 0i32;

        if first == e.len() {
            return None;
        }

        for i in first..e.len() {
            if !e[i].digit() {
                return None;
            }

            // Far beyond all floats, the exponent stops to grow.
            if size < 100_000_000 {
                size = size * 10 + (e[i] - '0') as i32;
            }
        }

        power = __add_sat(power, if signed && e[0] == '-' { 0 - size } else { size });
    }

    if kept == 0 {
        to[n] = '0';
        n += 1;
    }

    // Digits that are left out only tell that the number is above what is there.
    if more {
        to[n] = '1';
        n += 1;
        power = __sub_sat(power, 1);
    }

    #[unsafe(mem, ffi)]
    snprintf((to as *mut u8).at(n), LONG - n, "e%d\0" as *const u8, power);

    Some(())
}

impl Parse for f32 {
    fn parse(text: &str) -> Option<f32> {
        // `for_c` sets all that C reads, up to the zero.
        let mut all = #[unsafe(mem)] __unset::<[u8; LONG]>();

        for_c(text, &mut all)?;

        Some(
            #[unsafe(ffi)]
            strtof(&all as *const u8, ptr::null_mut::<*mut u8>()),
        )
    }
}

impl Parse for f64 {
    fn parse(text: &str) -> Option<f64> {
        // `for_c` sets all that C reads, up to the zero.
        let mut all = #[unsafe(mem)] __unset::<[u8; LONG]>();

        for_c(text, &mut all)?;

        Some(
            #[unsafe(ffi)]
            strtod(&all as *const u8, ptr::null_mut::<*mut u8>()),
        )
    }
}
