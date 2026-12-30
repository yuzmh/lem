#[test]
fn limits_follow_from_the_type() {
    same!(u8::maxvalue(), 255);
    same!(i8::minvalue(), -128);
    same!(i64::maxvalue(), 9223372036854775807);
    same!(u128::maxvalue(), 340282366920938463463374607431768211455);
}

#[test]
fn smallest_and_largest_of_two() {
    same!(3.min(-4), -4);
    same!(3.max(-4), 3);
    same!(12u32.clamp(1, 10), 10);
    same!(0u32.clamp(1, 10), 1);
}

#[test]
fn distances_from_zero() {
    same!((-5i32).abs(), 5);
    same!(i8::minvalue().unsignedabs(), 128);
    same!((-9i64).signum(), -1);
    same!(3u32.absdiff(10), 7);
}

#[test]
fn bits_are_counted_in_each_width() {
    same!(0u8.countones(), 0);
    same!((-1i8).countones(), 8);
    same!(0xf0u32.countzeros(), 28);
    same!(u128::maxvalue().countones(), 128);
}

#[test]
fn zeros_at_both_ends() {
    same!(1u32.leadingzeros(), 31);
    same!(0u64.leadingzeros(), 64);
    same!(0u64.trailingzeros(), 64);
    same!(8u16.trailingzeros(), 3);
    same!((-1i64).leadingzeros(), 0);
    same!((1u128 << 100).trailingzeros(), 100);
    same!(1u128.leadingzeros(), 127);
}

#[test]
fn rotating_wraps_around() {
    same!(0x80000001u32.rotateleft(1), 3);
    same!(3u32.rotateright(1), 0x80000001);
    same!(0x81u8.rotateleft(4), 0x18);
    same!(1u64.rotateright(1), 0x8000000000000000);
    same!((-2i8).rotateleft(1), -3);
    same!(5u16.rotateleft(16), 5);
}

#[test]
fn bytes_and_bits_reverse() {
    same!(0x1234u16.swapbytes(), 0x3412);
    same!(0x11223344u32.swapbytes(), 0x44332211);
    same!(0x0102030405060708u64.swapbytes(), 0x0807060504030201);
    same!(1u8.reversebits(), 128);
    same!(1u32.reversebits(), 0x80000000);
    same!(1u128.reversebits(), 1u128 << 127);
}

#[test]
fn powers_of_two() {
    assert!(64u32.ispoweroftwo());
    assert!(!0u32.ispoweroftwo());
    same!(0u32.nextpoweroftwo(), 1);
    same!(5u32.nextpoweroftwo(), 8);
    same!(64u32.nextpoweroftwo(), 64);
}

#[test]
fn checked_forms_say_none_when_a_result_does_not_fit() {
    same!(200u8.checkedadd(55), Some(255));
    same!(200u8.checkedadd(56), None);
    same!(0u32.checkedsub(1), None);
    same!((-128i8).checkedsub(1), None);
    same!(i64::maxvalue().checkedmul(2), None);
    same!((-4i32).checkedmul(5), Some(-20));
    same!(u128::maxvalue().checkedmul(2), None);
    same!(i128::minvalue().checkedmul(-1), None);
    same!(1u32.checkeddiv(0), None);
    same!(i32::minvalue().checkedrem(-1), None);
    same!(0u32.checkedneg(), Some(0));
    same!(1u32.checkedneg(), None);
}

#[test]
fn overflowing_forms_wrap_and_tell() {
    same!(255u8.overflowingadd(2), (1, true));
    same!(5u32.overflowingsub(6), (4294967295, true));
    same!(100i8.overflowingmul(2), (-56, true));
    same!(10i64.overflowingmul(-10), (-100, false));
}

#[test]
fn saturating_forms_stop_at_the_ends() {
    same!(200u8.saturatingadd(100), 255);
    same!(1u8.saturatingsub(2), 0);
    same!((-100i8).saturatingadd(-100), -128);
    same!(100i8.saturatingsub(-100), 127);
    same!((-100i8).saturatingmul(2), -128);
    same!(100i8.saturatingmul(2), 127);
}

#[test]
fn powers() {
    same!(3u64.pow(0), 1);
    same!(3u64.pow(20), 3486784401);
    same!(2u8.checkedpow(8), None);
    same!(16u8.checkedpow(1), Some(16));
    same!(2u8.wrappingpow(9), 0);
}

#[test(panic)]
fn a_power_that_does_not_fit_ends_the_program() {
    2u8.pow(8);
}

#[test]
fn divisions_round_in_the_direction_they_say() {
    same!(7.divceil(2), 4);
    same!((-7).divceil(2), -3);
    same!(7.divfloor(-2), -4);
    same!((-7).modfloor(2), 1);
    same!(7.modfloor(-2), -1);
}

#[test]
fn greatest_common_divisor() {
    same!(48u32.gcd(18), 6);
    same!((-48i32).gcd(18), 6);
    same!(0u32.gcd(5), 5);
}

#[test]
fn square_roots_round_down() {
    same!(0u32.isqrt(), 0);
    same!(15u32.isqrt(), 3);
    same!(16u32.isqrt(), 4);
    same!(u64::maxvalue().isqrt(), 4294967295);
    same!(u128::maxvalue().isqrt(), 18446744073709551615);
}

#[test]
fn square_roots_agree_with_their_squares() {
    let mut n = 0u64;

    while n < 100000 {
        let r = n.isqrt();

        assert!(r * r <= n && (r + 1) * (r + 1) > n);
        n += 7;
    }
}

#[test]
fn logarithms_round_down() {
    same!(1u32.ilog2(), 0);
    same!(1023u32.ilog2(), 9);
    same!(999u32.ilog10(), 2);
    same!(1000u32.ilog10(), 3);
}

const KNOWN: u32 = 0xffu32.countones();

#[test]
fn methods_run_in_constants() {
    same!(KNOWN, 8);
}
