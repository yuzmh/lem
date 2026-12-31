// The constants are the closest numbers of their type to the true ones.
#[test]
fn constants_of_f64() {
    same!(__bits::<u64>(f64::PI), 0x400921fb54442d18);
    same!(__bits::<u64>(f64::TAU), 0x401921fb54442d18);
    same!(__bits::<u64>(f64::E), 0x4005bf0a8b145769);
    same!(__bits::<u64>(f64::LN2), 0x3fe62e42fefa39ef);
    same!(__bits::<u64>(f64::LN10), 0x40026bb1bbb55516);
    same!(__bits::<u64>(f64::LOG2E), 0x3ff71547652b82fe);
    same!(__bits::<u64>(f64::LOG10E), 0x3fdbcb7b1526e50e);
    same!(__bits::<u64>(f64::SQRT2), 0x3ff6a09e667f3bcd);
}

#[test]
fn constants_of_f32() {
    same!(__bits::<u32>(f32::PI), 0x40490fdb);
    same!(__bits::<u32>(f32::TAU), 0x40c90fdb);
    same!(__bits::<u32>(f32::E), 0x402df854);
    same!(__bits::<u32>(f32::LN2), 0x3f317218);
    same!(__bits::<u32>(f32::LN10), 0x40135d8e);
    same!(__bits::<u32>(f32::LOG2E), 0x3fb8aa3b);
    same!(__bits::<u32>(f32::LOG10E), 0x3ede5bd9);
    same!(__bits::<u32>(f32::SQRT2), 0x3fb504f3);
}

#[test]
fn limits_of_floats() {
    assert!(f32::MANT == 23 && f32::EXP == 8 && f64::MANT == 52 && f64::EXP == 11);
    assert!(f32::DIGITS == 6 && f64::DIGITS == 15);
    same!(f64::MAX, 1.7976931348623157e308);
    same!(f32::MAX, 3.4028234663852886e38);
    same!(f64::TINY, 2.2250738585072014e-308);
    same!(f32::TINY, 1.1754943508222875e-38);
    same!(f64::EPS, 2.220446049250313e-16);
    same!(f32::EPS, 1.1920928955078125e-7);
    assert!(1.0 + f64::EPS != 1.0 && 1.0 + f64::EPS / 2.0 == 1.0);
}

#[test]
fn floats_round() {
    same!(2.5f64.floor(), 2.0);
    same!((-2.5f64).floor(), -3.0);
    same!(2.5f64.ceil(), 3.0);
    same!((-2.5f64).trunc(), -2.0);
    same!(2.5f64.round(), 3.0);
    same!((-2.5f64).round(), -3.0);
    same!(0.49999999999999994f64.round(), 0.0);
    same!(1e300f64.floor(), 1e300);
    same!(1.5f32.round(), 2.0);
    assert!((-0.3f64).ceil() == 0.0 && f64::NAN.floor().nan());
}

#[test]
fn floats_compare() {
    same!((-3.0f64).abs(), 3.0);
    same!(1.0f64.min(2.0), 1.0);
    same!(1.0f64.max(f64::NAN), 1.0);
    same!(f64::NAN.min(1.0), 1.0);
    same!(3.0f64.sign(-0.0), -3.0);
    assert!(f64::NAN.nan() && !1.0f64.nan());
    assert!(1.0f64.finite() && !f64::INF.finite() && !f32::NAN.finite());
    assert!(f64::MAX < f64::INF && f64::MIN == -f64::MAX);
}

#[test]
fn square_roots() {
    same!(4.0f64.sqrt(), 2.0);
    same!(2.0f64.sqrt(), 1.4142135623730951);
    same!(16.0f32.sqrt(), 4.0);
    assert!((-1.0f64).sqrt().nan() && f64::INF.sqrt() == f64::INF);
}

fn spread(i: u64) -> u64 {
    core::hash::mix(i, 0)
}

// The software root, for processors without an instruction, gives what the processor does.
#[test]
fn soft_roots_are_exact() {
    for i in 0..20000u64 {
        let x = __bits::<f64>(spread(i) >> 1);

        if x.finite() {
            let soft = core::float::soft_sqrt(x);

            same!(__bits::<u64>(soft), __bits::<u64>(x.sqrt()));
        }
    }

    for i in 1..2000u64 {
        let x = __bits::<f64>(i);

        same!(core::float::soft_sqrt(x), x.sqrt());
        same!(core::float::soft_sqrt(i as u32 as f64), (i as u32 as f64).sqrt());
    }
}
