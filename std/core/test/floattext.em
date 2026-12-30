use core::fmt::Buffer;

extern "C" {
    fn snprintf(to: *mut u8, size: usize, format: *const u8, ...) -> i32;
    fn strtod(from: *const u8, end: *mut *mut u8) -> f64;
    fn strtof(from: *const u8, end: *mut *mut u8) -> f32;
}

fn written(x: f64) -> Buffer<64> {
    let mut to = Buffer::<64>::new();

    x.debug(&mut to);
    to
}

fn shows(x: f64, want: &str) -> bool {
    written(x).text() == want
}

#[test]
fn whole_numbers_have_no_point() {
    assert!(shows(0.0, "0"));
    assert!(shows(1.0, "1"));
    assert!(shows(-2.0, "-2"));
    assert!(shows(100.0, "100"));
    assert!(shows(123456789012345.0, "123456789012345"));
}

#[test]
fn fractions_are_as_short_as_they_can_be() {
    assert!(shows(0.1, "0.1"));
    assert!(shows(0.3, "0.3"));
    assert!(shows(0.1 + 0.2, "0.30000000000000004"));
    assert!(shows(-1.5, "-1.5"));
    assert!(shows(0.0001, "0.0001"));
}

#[test]
fn large_and_small_numbers_have_an_exponent() {
    assert!(shows(1e20, "100000000000000000000"));
    assert!(shows(1e21, "1e+21"));
    assert!(shows(1e300, "1e+300"));
    assert!(shows(0.00001, "1e-05"));
    assert!(shows(1.5e-7, "1.5e-07"));
}

#[test]
fn special_values_have_names() {
    assert!(shows(f64::infinity(), "inf"));
    assert!(shows(-f64::infinity(), "-inf"));
    assert!(shows(f64::nan(), "nan"));
    assert!(shows(-0.0, "-0"));
}

#[test]
fn the_ends_of_the_range() {
    assert!(shows(f64::maxvalue(), "1.7976931348623157e+308"));
    assert!(shows(4.9e-324, "5e-324"));
    assert!(shows(2.2250738585072014e-308, "2.2250738585072014e-308"));
    assert!(shows(2.225073858507201e-308, "2.225073858507201e-308"));
    assert!(shows(9007199254740993.0, "9007199254740992"));
}

#[test]
fn a_short_float_keeps_its_own_digits() {
    let mut to = Buffer::<64>::new();

    write!(
        &mut to,
        0.1f32,
        " ",
        16777216.0f32,
        " ",
        f32::maxvalue(),
        " ",
        1.0e-45f32
    );

    same!(to.text(), "0.1 16777216 3.4028235e+38 1e-45");
}

// The number of digits that C needs at least, for a number that reads back.
fn needed(x: f64, single: bool) -> usize {
    let mut text = [0u8; 64];
    let at = &mut text as *mut u8;

    for size in 1..18i32 {
        #[unsafe(mem, ffi)]
        {
            snprintf(at, 64, "%.*e\0".bytes() as *const u8, size - 1, x);

            let back = if single {
                strtof(at as *const u8, zero::<*mut *mut u8>()) as f64
            } else {
                strtod(at as *const u8, zero::<*mut *mut u8>())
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

        if !c.isdigit() {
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

fn reads(text: &str, single: bool) -> f64 {
    let mut ended = [0u8; 64];

    for i in 0..text.len() {
        ended[i] = text.bytes()[i];
    }

    #[unsafe(ffi, mem)]
    if single {
        strtof(&ended as *const u8, zero::<*mut *mut u8>()) as f64
    } else {
        strtod(&ended as *const u8, zero::<*mut *mut u8>())
    }
}

fn spread(i: u64) -> u64 {
    let x = i *% 0x9e3779b97f4a7c15;

    (x ^ x >> 29) *% 0xbf58476d1ce4e5b9
}

#[test]
fn random_doubles_read_back_and_are_shortest() {
    for i in 0..20000u64 {
        let x = bits::<f64>(spread(i));

        if x.isfinite() && x != 0.0 {
            let text = written(x);

            same!(bits::<u64>(reads(text.text(), false)), bits::<u64>(x));
            same!(digits(text.text()), needed(x, false));
        }
    }
}

#[test]
fn random_floats_read_back_and_are_shortest() {
    for i in 0..20000u64 {
        let x = bits::<f32>(spread(i) as u32);

        if x.isfinite() {
            let mut text = Buffer::<64>::new();

            x.debug(&mut text);

            same!(bits::<u32>(reads(text.text(), true) as f32), bits::<u32>(x));
            // At a power of two, C needs one more digit than there is need for.
            assert!(digits(text.text()) <= needed(x as f64, true));
        }
    }
}

#[test]
fn powers_of_two_read_back() {
    for e in 1..2047u64 {
        let x = bits::<f64>(e << 52);
        let text = written(x);

        same!(bits::<u64>(reads(text.text(), false)), bits::<u64>(x));
        assert!(digits(text.text()) <= needed(x, false));
    }
}

#[test]
fn small_subnormals_read_back() {
    for i in 1..3000u64 {
        let x = bits::<f64>(i);

        same!(bits::<u64>(reads(written(x).text(), false)), i);
    }
}
