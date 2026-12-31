#[test]
fn limits_follow_from_the_type() {
    same!(u8::max_value(), 255);
    same!(i8::min_value(), -128);
    same!(i64::max_value(), 9223372036854775807);
    same!(u128::max_value(), 340282366920938463463374607431768211455);
}

#[test]
fn two_numbers_compare_and_clamp() {
    same!(3.min(-4), -4);
    same!(3.max(-4), 3);
    same!(12u32.clamp(1, 10), 10);
    same!(0u32.clamp(1, 10), 1);
    same!((-5i32).abs(), 5);
    same!(3u32.abs_diff(10), 7);
}

#[test]
fn bits_are_counted_in_each_width() {
    same!(0u8.count_ones(), 0);
    same!((-1i8).count_ones(), 8);
    same!(u128::max_value().count_ones(), 128);
    same!(1u32.leading_zeros(), 31);
    same!(0u64.leading_zeros(), 64);
    same!((-1i64).leading_zeros(), 0);
    same!(1u128.leading_zeros(), 127);
    same!(0u64.trailing_zeros(), 64);
    same!(8u16.trailing_zeros(), 3);
    same!((1u128 << 100).trailing_zeros(), 100);
}

#[test]
fn rotating_and_swapping() {
    same!(0x80000001u32.rotate_left(1), 3);
    same!(3u32.rotate_right(1), 0x80000001);
    same!(0x81u8.rotate_left(4), 0x18);
    same!((-2i8).rotate_left(1), -3);
    same!(5u16.rotate_left(16), 5);
    same!(0x1234u16.swap_bytes(), 0x3412);
    same!(0x11223344u32.swap_bytes(), 0x44332211);
    same!(0x0102030405060708u64.swap_bytes(), 0x0807060504030201);
}

#[test]
fn powers_of_two() {
    assert!(64u32.is_power_of_two() && !0u32.is_power_of_two());
    same!(0u32.next_power_of_two(), 1);
    same!(5u32.next_power_of_two(), 8);
    same!(64u32.next_power_of_two(), 64);
    same!(1u32.ilog2(), 0);
    same!(1023u32.ilog2(), 9);
}

#[test]
fn checked_forms_say_none_when_a_result_does_not_fit() {
    same!(200u8.checked_add(55), Some(255));
    same!(200u8.checked_add(56), None);
    same!(0u32.checked_sub(1), None);
    same!((-128i8).checked_sub(1), None);
    same!(i64::max_value().checked_mul(2), None);
    same!((-4i32).checked_mul(5), Some(-20));
    same!(u128::max_value().checked_mul(2), None);
    same!(i128::min_value().checked_mul(-1), None);
    same!(1u32.checked_div(0), None);
    same!(i32::min_value().checked_rem(-1), None);
    same!(3u64.checked_pow(20), Some(3486784401));
    same!(2u8.checked_pow(8), None);
}

#[test]
fn wrapping_forms_tell() {
    same!(255u8.overflowing_add(2), (1, true));
    same!(5u32.overflowing_sub(6), (4294967295, true));
    same!(100i8.overflowing_mul(2), (-56, true));
    same!(10i64.overflowing_mul(-10), (-100, false));
}

#[test]
fn saturating_forms_stop_at_the_ends() {
    same!(200u8.saturating_add(100), 255);
    same!(1u8.saturating_sub(2), 0);
    same!((-100i8).saturating_add(-100), -128);
    same!(100i8.saturating_sub(-100), 127);
    same!((-100i8).saturating_mul(2), -128);
    same!(100i8.saturating_mul(2), 127);
}

#[test(panic)]
fn a_power_that_does_not_fit_ends_the_program() {
    2u8.pow(8);
}

#[test]
fn division_rounds_up() {
    same!(7.div_ceil(2), 4);
    same!((-7).div_ceil(2), -3);
    same!(6.div_ceil(2), 3);
}

const KNOWN: u32 = 0xffu32.count_ones();

#[test]
fn methods_run_in_constants() {
    same!(KNOWN, 8);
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
    assert!((-0.3f64).ceil() == 0.0 && f64::nan().floor().is_nan());
}

#[test]
fn floats_compare() {
    same!((-3.0f64).abs(), 3.0);
    same!(1.0f64.min(2.0), 1.0);
    same!(1.0f64.max(f64::nan()), 1.0);
    same!(f64::nan().min(1.0), 1.0);
    same!(3.0f64.copysign(-0.0), -3.0);
    assert!(f64::nan().is_nan() && !1.0f64.is_nan());
    assert!(1.0f64.is_finite() && !f64::infinity().is_finite() && !f32::nan().is_finite());
    assert!(f64::max_value() < f64::infinity() && f64::min_value() == -f64::max_value());
}

#[test]
fn square_roots() {
    same!(4.0f64.sqrt(), 2.0);
    same!(2.0f64.sqrt(), 1.4142135623730951);
    same!(16.0f32.sqrt(), 4.0);
    assert!((-1.0f64).sqrt().is_nan() && f64::infinity().sqrt() == f64::infinity());
}

fn spread(i: u64) -> u64 {
    core::hash::mix(i, 0)
}

// The software root, for processors without an instruction, gives what the processor does.
#[test]
fn soft_roots_are_exact() {
    for i in 0..20000u64 {
        let x = core::mem::bits::<f64>(spread(i) >> 1);

        if x.is_finite() {
            let soft = core::num::soft_root(x);

            same!(core::mem::bits::<u64>(soft), core::mem::bits::<u64>(x.sqrt()));
        }
    }

    for i in 1..2000u64 {
        let x = core::mem::bits::<f64>(i);

        same!(core::num::soft_root(x), x.sqrt());
        same!(core::num::soft_root(i as u32 as f64), (i as u32 as f64).sqrt());
    }
}
