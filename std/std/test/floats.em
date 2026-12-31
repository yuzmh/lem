// Floats as texts, compared with what a library for C does.

use core::{fmt::Buf, hash::mix};

extern "C" {
    fn snprintf(to: *mut u8, size: usize, format: *const u8, ...) -> i32;
    fn strtod(from: *const u8, end: *mut *mut u8) -> f64;
    fn strtof(from: *const u8, end: *mut *mut u8) -> f32;
}

fn written(x: f64) -> Buf<64> {
    let mut to = Buf::<64>::new();

    x.debug(&mut to);
    to
}

fn shows(x: f64, want: &str) -> bool {
    written(x).text() == want
}

#[test]
fn whole_numbers_have_no_point() {
    assert!(shows(0.0, "0") && shows(-0.0, "-0"));
    assert!(shows(1.0, "1") && shows(-2.0, "-2") && shows(100.0, "100"));
    assert!(shows(123456789012345.0, "123456789012345"));
}

#[test]
fn fractions_are_as_short_as_they_can_be() {
    assert!(shows(0.1, "0.1") && shows(0.3, "0.3") && shows(-1.5, "-1.5"));
    assert!(shows(0.1 + 0.2, "0.30000000000000004"));
    assert!(shows(0.0001, "0.0001"));
}

#[test]
fn large_and_small_numbers_have_an_exponent() {
    assert!(shows(1e20, "100000000000000000000"));
    assert!(shows(1e21, "1e+21") && shows(1e300, "1e+300"));
    assert!(shows(0.00001, "1e-05") && shows(1.5e-7, "1.5e-07"));
}

#[test]
fn special_values_have_names() {
    assert!(shows(f64::INF, "inf") && shows(-f64::INF, "-inf"));
    assert!(shows(f64::NAN, "nan"));
}

#[test]
fn the_ends_of_the_range() {
    assert!(shows(f64::MAX, "1.7976931348623157e+308"));
    assert!(shows(4.9e-324, "5e-324"));
    assert!(shows(2.2250738585072014e-308, "2.2250738585072014e-308"));
    assert!(shows(2.225073858507201e-308, "2.225073858507201e-308"));
    assert!(shows(9007199254740993.0, "9007199254740992"));
}

#[test]
fn a_short_float_keeps_its_own_digits() {
    let mut to = Buf::<64>::new();

    write!(
        &mut to,
        0.1f32,
        " ",
        16777216.0f32,
        " ",
        f32::MAX,
        " ",
        1.0e-45f32
    );

    same!(to.text(), "0.1 16777216 3.4028235e+38 1e-45");
}

// Returns `text` with a zero behind it, for C.
fn ended(text: &str) -> [u8; 1200] {
    let mut all = [0u8; 1200];

    all[..text.len()].set(text.bytes());
    all
}

fn read64(text: &str) -> u64 {
    let all = ended(text);

    #[unsafe(ffi)]
    __bits::<u64>(strtod(&all as *const u8, 0 as usize as *mut *mut u8))
}

fn read32(text: &str) -> u32 {
    let all = ended(text);

    #[unsafe(ffi)]
    __bits::<u32>(strtof(&all as *const u8, 0 as usize as *mut *mut u8))
}

// The number of digits that C needs at least, for a number that reads back.
fn needed(x: f64, single: bool) -> usize {
    let mut text = [0u8; 64];
    let at = &mut text as *mut u8;

    for size in 1..18i32 {
        #[unsafe(mem, ffi)]
        {
            snprintf(at, 64, "%.*e\0".bytes() as *const u8, size - 1, x);

            let end = 0 as usize as *mut *mut u8;
            let back = if single {
                strtof(at as *const u8, end) as f64
            } else {
                strtod(at as *const u8, end)
            };

            if back == x {
                return size as usize;
            }
        }
    }

    17
}

// The digits of a text without sign, point, exponent and the zeros around them.
fn digits(text: &str) -> usize {
    let mut n = 0usize;
    let mut zeros = 0usize;

    for c in text.bytes() {
        if *c == 'e' {
            break;
        }

        if !c.digit() {
            continue;
        }

        if *c != '0' {
            n += zeros + 1;
            zeros = 0;
        } else if n > 0 {
            zeros += 1;
        }
    }

    n
}

// The text of `x` reads back as `x` with both, and is as short as can be.
fn round_trip(x: f64) {
    if !x.finite() {
        return;
    }

    let text = written(x);

    same!(read64(text.text()), __bits::<u64>(x));
    same!(__bits::<u64>(text.text().parse::<f64>().get()), __bits::<u64>(x));
    assert!(digits(text.text()) <= needed(x, false));
}

#[test]
fn random_doubles_read_back_and_are_shortest() {
    for i in 0..10000u64 {
        round_trip(__bits::<f64>(mix(i, 1)));
    }
}

#[test]
fn random_floats_read_back_and_are_shortest() {
    for i in 0..10000u64 {
        let x = __bits::<f32>(mix(i, 2) as u32);

        if x.finite() {
            let mut text = Buf::<64>::new();

            x.debug(&mut text);

            same!(read32(text.text()), __bits::<u32>(x));
            same!(__bits::<u32>(text.text().parse::<f32>().get()), __bits::<u32>(x));
            // At a power of two, C needs one more digit than there is need for.
            assert!(digits(text.text()) <= needed(x as f64, true));
        }
    }
}

#[test]
fn powers_of_two_read_back() {
    for e in 1..2047u64 {
        round_trip(__bits::<f64>(e << 52));
    }
}

#[test]
fn small_subnormals_read_back() {
    for i in 1..2000u64 {
        round_trip(__bits::<f64>(i));
    }
}

// Both read a text of random digits, a point somewhere and a power of ten.
fn compare(seed: u64, most: u64) {
    let mut text = Buf::<1100>::new();
    let n = 1 + mix(seed, 0) % most;
    let point = mix(seed, 1) % (n + 1);

    for i in 0..n {
        if i == point {
            write!(&mut text, ".");
        }

        write!(&mut text, mix(seed, i + 2) % 10);
    }

    write!(&mut text, "e", (mix(seed, 9999) % 700) as i32 - 350);

    same!(__bits::<u64>(text.text().parse::<f64>().get()), read64(text.text()));
    same!(__bits::<u32>(text.text().parse::<f32>().get()), read32(text.text()));
}

#[test]
fn short_texts_read_as_in_c() {
    for i in 0..20000u64 {
        compare(i, 22);
    }
}

#[test]
fn long_texts_read_as_in_c() {
    for i in 0..300u64 {
        compare(i, 1000);
    }
}

// Halfway between two numbers, or nearly so, is where rounding is hardest.
#[test]
fn texts_in_the_middle_round_to_even() {
    let all = [
        "9007199254740993",
        "9007199254740995",
        "9007199254740993.00000000000000000000000000001",
        "1.00000000000000011102230246251565404236316680908203125",
        "1.00000000000000011102230246251565404236316680908203124",
        "1.00000000000000011102230246251565404236316680908203126",
        "2.4703282292062327208828439643411068618e-324",
        "2.4703282292062328e-324",
        "1.7976931348623158e308",
        "1.797693134862315808e308",
        "2.2250738585072011e-308",
        "16777217",
        "1e400",
        "1e-400",
        "-0.0e10",
        "000000000000000000000000000000.1",
        "100000000000000000000000000000000000000",
    ];

    for x in &all {
        same!(__bits::<u64>(x.parse::<f64>().get()), read64(x));
        same!(__bits::<u32>(x.parse::<f32>().get()), read32(x));
    }
}

#[test]
fn floats() {
    same!("2.5e3".parse::<f64>(), Some(2500.0));
    same!("-.5".parse::<f64>(), Some(-0.5));
    same!("5.".parse::<f64>(), Some(5.0));
    same!("0.1".parse::<f32>(), Some(0.1f32));
    same!("Infinity".parse::<f64>(), Some(f64::INF));
    same!("-inf".parse::<f64>(), Some(-f64::INF));
    assert!("NaN".parse::<f64>().get().nan());
    same!("1e99999999999999999999".parse::<f64>(), Some(f64::INF));
    same!("1e-99999999999999999999".parse::<f64>(), Some(0.0));
}

#[test]
fn floats_that_are_none() {
    let all = ["", ".", "e1", "1e", "1e+", "1.2.3", "1x", " 1", "--1", "infin"];

    for x in &all {
        same!(x.parse::<f64>(), None);
    }
}

#[test]
fn fixed_digits() {
    let mut to = Buf::<500>::new();

    write!(&mut to, std::fixed(2.0 / 3.0, 2), " ", std::fixed(-1.5f32, 0), " ", std::fixed(1e21, 1));
    same!(to.text(), "0.67 -2 1000000000000000000000.0");
    to.clear();
    write!(&mut to, std::fixed(f64::MAX, 60));
    same!(to.text().len(), 370);
}
