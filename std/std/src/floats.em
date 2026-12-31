// Floats from texts, and with a number of digits, by the library for C.

use core::{fmt::Write, ptr};

#[when(libc)]
extern "C" {
    fn snprintf(to: *mut u8, size: usize, format: *const u8, ...) -> i32;
    fn strtod(from: *const u8, end: *mut *mut u8) -> f64;
    fn strtof(from: *const u8, end: *mut *mut u8) -> f32;
}

// A float with a number of digits.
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
        let mut all = #[unsafe(mem)] __unset::<[u8; 384]>();
        let n = #[unsafe(ffi)]
        snprintf(&mut all as *mut u8, 384, "%.*f\0" as *const u8, self.digits, self.value)
            as usize;

        // C writes the point of its locale.
        if self.digits > 0 && self.value.finite() {
            all[n - 1 - self.digits as usize] = '.';
        }

        to.write(#[unsafe(mem)] __text(&all[..n]));
    }
}

// Longest text for C: no digit after the 768th changes which float is the closest one.
const LONG: usize = 800;

const TENS: [f64; 16] = [
    1e0, 1e1, 1e2, 1e3, 1e4, 1e5, 1e6, 1e7, 1e8, 1e9, 1e10, 1e11, 1e12, 1e13, 1e14, 1e15,
];

// The value of up to 15 digits with a point. Both numbers of the division are exact, so its
// result is the closest float.
fn simple(text: &str) -> Option<f64> {
    let all = text.strip_start("-").or(text).bytes();
    let mut n = 0u64;
    let mut behind = 0usize;
    let mut point = 0usize;

    let size = all.len() - all.has(&'.') as usize;

    if size == 0 || size > 15 {
        return None;
    }

    for c in all {
        if c.digit() {
            n = n * 10 + (*c - '0') as u64;
            behind += point;
        } else if *c == '.' && point == 0 {
            point = 1;
        } else {
            return None;
        }
    }

    let x = n as f64 / TENS[behind];

    Some(if all.len() < text.len() { -x } else { x })
}

fn is_word(text: &[u8], word: &str) -> bool {
    let mut same = text.len() == word.len();

    for i in 0..text.len().min(word.len()) {
        same = same && text[i].lc() == word.bytes()[i];
    }

    same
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
        if let Some(x) = simple(text) {
            return Some(x);
        }

        // `for_c` sets all that C reads, up to the zero.
        let mut all = #[unsafe(mem)] __unset::<[u8; LONG]>();

        for_c(text, &mut all)?;

        Some(
            #[unsafe(ffi)]
            strtod(&all as *const u8, ptr::null_mut::<*mut u8>()),
        )
    }
}
