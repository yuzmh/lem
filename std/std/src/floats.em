// Floats as texts, and from texts, by the library for C.

use core::{fmt::Write, ptr};

#[when(libc)]
extern "C" {
    fn snprintf(to: *mut u8, size: usize, format: *const u8, ...) -> i32;
    fn strtod(from: *const u8, end: *mut *mut u8) -> f64;
    fn strtof(from: *const u8, end: *mut *mut u8) -> f32;
    fn atoi(text: *const u8) -> i32;
}

// A number with `n` digits after the first one, as `-d.ddde+XX` and a zero.
fn scientific(x: f64, n: i32, to: &mut [u8; 32]) {
    #[unsafe(ffi)]
    snprintf(to as *mut u8, 32, "%.*e\0" as *const u8, n, x);
}

// Writes the shortest text that reads back as `x`, which is an `f32` if `single`: without an
// exponent from 0.0001 to below 1e21.
fn shortest<W: Write>(to: &mut W, x: f64, single: bool) {
    if !x.is_finite() {
        to.write(if x.is_nan() { "nan" } else if x < 0.0 { "-inf" } else { "inf" }.bytes());
        return;
    }

    // Below the smallest normal number, fewer digits can be enough. Above it, a text of up to
    // 6 digits of an `f32`, or 15 of an `f64`, comes back with the zeros behind it.
    let small = x.abs() < if single { 1.1754943508222875e-38 } else { 2.2250738585072014e-308 };
    let mut n = if small { 0i32 } else if single { 5 } else { 14 };
    let mut all = [0u8; 32];

    loop {
        scientific(x, n, &mut all);

        let at = &all as *const u8;
        let same = #[unsafe(ffi)]
        if single {
            strtof(at, ptr::null_mut::<*mut u8>()) as f64 == x
        } else {
            strtod(at, ptr::null_mut::<*mut u8>()) == x
        };

        if same || n == 16 {
            break;
        }

        n += 1;
    }

    // Take the digits without the zeros at their end, and the exponent.
    let mut digits = [0u8; 20];
    let mut count = 0usize;
    let mut at = 0usize;

    if all[0] == '-' {
        to.write("-".bytes());
        at = 1;
    }

    while at < 31 && all[at] != 'e' {
        if all[at].is_digit() && count < 20 {
            digits[count] = all[at];
            count += 1;
        }

        at += 1;
    }

    while count > 1 && digits[count - 1] == '0' {
        count -= 1;
    }

    let first = #[unsafe(ffi)]
    atoi((&all as *const u8).at((at + 1).min(31)));
    let zeros = "00000000000000000000".bytes();

    if first < -4 || first >= 21 {
        to.write(&digits[..1]);

        if count > 1 {
            to.write(".".bytes());
            to.write(&digits[1..count]);
        }

        let mut end = at;

        while end < 31 && all[end] != 0 {
            end += 1;
        }

        to.write(&all[at..end]);
    } else if first < 0 {
        to.write("0.".bytes());
        to.write(&zeros[..(-1 - first) as usize]);
        to.write(&digits[..count]);
    } else {
        let whole = first as usize + 1;

        to.write(&digits[..whole.min(count)]);

        if count > whole {
            to.write(".".bytes());
            to.write(&digits[whole..count]);
        } else {
            to.write(&zeros[..whole - count]);
        }
    }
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

// Longest text for C: no digit after the 768th changes which float is the closest one.
const LONG: usize = 800;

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
        to[n..n + rest.len()].copy_from(rest);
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
        } else if x.is_digit() {
            seen = true;

            if kept < 780 && (kept > 0 || x != '0') {
                to[n] = x;
                n += 1;
                kept += 1;
                power = power.saturating_sub(if point { 1 } else { 0 });
            } else if kept == 0 {
                power = power.saturating_sub(if point { 1 } else { 0 });
            } else {
                more = more || x != '0';
                power = power.saturating_add(if point { 0 } else { 1 });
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
            if !e[i].is_digit() {
                return None;
            }

            size = size.saturating_mul(10).saturating_add((e[i] - '0') as i32);
        }

        power = power.saturating_add(if signed && e[0] == '-' { 0 - size } else { size });
    }

    if kept == 0 {
        to[n] = '0';
        n += 1;
    }

    // Digits that are left out only tell that the number is above what is there.
    if more {
        to[n] = '1';
        n += 1;
        power = power.saturating_sub(1);
    }

    #[unsafe(mem, ffi)]
    snprintf((to as *mut u8).at(n), LONG - n, "e%d\0" as *const u8, power);

    Some(())
}

impl Parse for f32 {
    fn parse(text: &str) -> Option<f32> {
        let mut all = [0u8; LONG];

        for_c(text, &mut all)?;

        Some(
            #[unsafe(ffi)]
            strtof(&all as *const u8, ptr::null_mut::<*mut u8>()),
        )
    }
}

impl Parse for f64 {
    fn parse(text: &str) -> Option<f64> {
        let mut all = [0u8; LONG];

        for_c(text, &mut all)?;

        Some(
            #[unsafe(ffi)]
            strtod(&all as *const u8, ptr::null_mut::<*mut u8>()),
        )
    }
}
