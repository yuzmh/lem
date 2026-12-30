extern "C" {
    fn strtod(from: *const u8, end: *mut *mut u8) -> f64;
    fn strtof(from: *const u8, end: *mut *mut u8) -> f32;
    fn snprintf(to: *mut u8, size: usize, format: *const u8, ...) -> i32;
}

#[test]
fn whole_numbers() {
    same!("42".parse::<u32>(), Some(42));
    same!("-128".parse::<i8>(), Some(-128));
    same!("+7".parse::<i64>(), Some(7));
    same!(
        "340282366920938463463374607431768211455".parse::<u128>(),
        Some(u128::maxvalue())
    );
}

#[test]
fn whole_numbers_that_are_not() {
    same!("".parse::<u32>(), None);
    same!("-".parse::<i32>(), None);
    same!("-1".parse::<u32>(), None);
    same!("128".parse::<i8>(), None);
    same!("1.5".parse::<u32>(), None);
    same!(" 1".parse::<u32>(), None);
}

#[test]
fn other_bases() {
    same!(u32::parsebase("ff", 16), Some(255));
    same!(u32::parsebase("FF", 16), Some(255));
    same!(i32::parsebase("-101", 2), Some(-5));
    same!(u64::parsebase("zz", 36), Some(1295));
    same!(u32::parsebase("2", 2), None);
}

#[test]
fn booleans() {
    same!("true".parse::<bool>(), Some(true));
    same!("false".parse::<bool>(), Some(false));
    same!("yes".parse::<bool>(), None);
}

fn double(text: &str) -> u64 {
    bits::<u64>(text.parse::<f64>().get())
}

#[test]
fn floats_have_points_and_exponents() {
    same!("1.5".parse::<f64>(), Some(1.5));
    same!("-2e3".parse::<f64>(), Some(-2000.0));
    same!(".5".parse::<f64>(), Some(0.5));
    same!("5.".parse::<f64>(), Some(5.0));
    same!("12E-1".parse::<f32>(), Some(1.2f32));
    same!(double("-0"), 0x8000000000000000);
}

#[test]
fn special_words() {
    same!("inf".parse::<f64>(), Some(f64::infinity()));
    same!("-Infinity".parse::<f64>(), Some(-f64::infinity()));
    assert!("NaN".parse::<f64>().get().isnan());
}

#[test]
fn texts_that_are_no_floats() {
    same!("".parse::<f64>(), None);
    same!(".".parse::<f64>(), None);
    same!("e5".parse::<f64>(), None);
    same!("1e".parse::<f64>(), None);
    same!("1.2.3".parse::<f64>(), None);
    same!("1 ".parse::<f64>(), None);
}

#[test]
fn floats_out_of_range() {
    same!("1e400".parse::<f64>(), Some(f64::infinity()));
    same!("1e-400".parse::<f64>(), Some(0.0));
    same!(
        "1e99999999999999999999".parse::<f64>(),
        Some(f64::infinity())
    );
    same!("0e99999".parse::<f64>(), Some(0.0));
    same!("1e39".parse::<f32>(), Some(f32::infinity()));
}

#[test]
fn halfway_goes_to_the_even_number() {
    same!("9007199254740993".parse::<f64>(), Some(9007199254740992.0));
    same!("9007199254740995".parse::<f64>(), Some(9007199254740996.0));
    same!(
        "9007199254740993.0000000000000000000001".parse::<f64>(),
        Some(9007199254740994.0)
    );
}

#[test]
fn hard_cases() {
    same!(double("2.2250738585072011e-308"), 0x000fffffffffffff);
    same!(double("2.2250738585072014e-308"), 0x0010000000000000);
    same!(double("4.9406564584124654e-324"), 1);
    same!(double("2.4703282292062328e-324"), 1);
    same!(double("2.4703282292062327e-324"), 0);
    same!(double("1.7976931348623157e308"), 0x7fefffffffffffff);
    same!(double("1.7976931348623159e308"), 0x7ff0000000000000);
}

fn spread(i: u64) -> u64 {
    let x = i *% 0x9e3779b97f4a7c15;

    (x ^ x >> 29) *% 0xbf58476d1ce4e5b9
}

// A text with up to 25 digits and an exponent, ended with a zero.
fn random(i: u64, to: &mut [u8; 48]) -> usize {
    let mut n = 0usize;
    let mut x = spread(i);
    let count = 1 + (x % 25) as usize;

    for k in 0..count {
        x = spread(x);
        to[n % 48] = '0' + (x % 10) as u8;
        n += 1;

        if k == 0 {
            to[n % 48] = '.';
            n += 1;
        }
    }

    to[n % 48] = 'e';
    n += 1;

    let e = (spread(x) % 660) as i32 - 330;
    let at = (&mut to[n..48]) as *mut u8;

    let used = #[unsafe(ffi)]
    snprintf(at, 48 - n, "%d\0".bytes() as *const u8, e);

    n + used as usize
}

#[test]
fn random_texts_agree_with_c() {
    for i in 0..20000u64 {
        let mut all = [0u8; 48];
        let n = random(i, &mut all);
        // A part of a `mut` array is borrowed as `&mut`, so take one that is not.
        let all = all;
        let text = utf8::check(&all[0..n]).get();
        let start = &all as *const u8;

        #[unsafe(ffi, mem)]
        {
            let want = strtod(start, zero::<*mut *mut u8>());
            let single = strtof(start, zero::<*mut *mut u8>());

            same!(double(text), bits::<u64>(want));
            same!(bits::<u32>(text.parse::<f32>().get()), bits::<u32>(single));
        }
    }
}

#[test]
fn very_long_numbers_keep_their_meaning() {
    let mut all = [48u8; 900];

    all[0] = '1';
    same!(
        utf8::check(&all).get().parse::<f64>(),
        Some(f64::infinity())
    );

    all[1] = '.';
    all[899] = '1';
    same!(utf8::check(&all).get().parse::<f64>(), Some(1.0));
}
