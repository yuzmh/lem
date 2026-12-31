#[test]
fn limits_follow_from_the_type() {
    same!(u8::MAX, 255);
    same!(i8::MIN, -128);
    same!(i64::MAX, 9223372036854775807);
    same!(u128::MAX, 340282366920938463463374607431768211455);
    assert!(u8::BITS == 8 && i64::BITS == 64 && u128::BITS == 128 && usize::BITS % 16 == 0);
    assert!(u64::MIN == 0 && i32::MAX == -(i32::MIN + 1));
}

#[test]
fn two_numbers_compare_and_clamp() {
    same!(3.min(-4), -4);
    same!(3.max(-4), 3);
    same!(12u32.clamp(1, 10), 10);
    same!(0u32.clamp(1, 10), 1);
    same!((-5i32).abs(), 5);
    same!(3u32.diff(10), 7);
}

#[test]
fn bits_are_counted_in_each_width() {
    same!(0u8.popcnt(), 0);
    same!((-1i8).popcnt(), 8);
    same!(u128::MAX.popcnt(), 128);
    same!(1u32.clz(), 31);
    same!(0u64.clz(), 64);
    same!((-1i64).clz(), 0);
    same!(1u128.clz(), 127);
    same!(0u64.ctz(), 64);
    same!(8u16.ctz(), 3);
    same!((1u128 << 100).ctz(), 100);
}

#[test]
fn rotating_and_swapping() {
    same!(0x80000001u32.rotl(1), 3);
    same!(3u32.rotr(1), 0x80000001);
    same!(0x81u8.rotl(4), 0x18);
    same!((-2i8).rotl(1), -3);
    same!(5u16.rotl(16), 5);
    same!(0x1234u16.bswap(), 0x3412);
    same!(0x11223344u32.bswap(), 0x44332211);
    same!(0x0102030405060708u64.bswap(), 0x0807060504030201);
    same!(1u8.bitrev(), 128);
    same!(0x80000001u32.bitrev(), 0x80000001);
}

#[test]
fn powers_of_two() {
    assert!(64u32.pow2() && !0u32.pow2() && !i8::MIN.pow2());
    same!(0u32.next_pow2(), 1);
    same!(5u32.next_pow2(), 8);
    same!(64u32.next_pow2(), 64);
    same!(65i8.log2(), 6);
    same!(33i8.next_pow2(), 64);
    same!(1u32.log2(), 0);
    same!(1023u32.log2(), 9);
}

#[test(panic)]
fn no_power_of_two_is_that_large() {
    core::mem::keep(65i8).next_pow2();
}

#[test]
fn powers() {
    same!(3u64.pow(20), 3486784401);
    same!(2u8.pow(7), 128);
    same!((-2i8).pow(7), -128);
    // The square after the last factor would not fit.
    same!(16u8.pow(1), 16);
    same!(0u32.pow(0), 1);
}

#[test(panic)]
fn a_power_that_does_not_fit_ends_the_program() {
    2u8.pow(8);
}

#[test]
fn division_rounds_up() {
    same!(7.div_up(2), 4);
    same!((-7).div_up(2), -3);
    same!(6.div_up(2), 3);
}

const KNOWN: u32 = 0xffu32.popcnt();

#[test]
fn methods_run_in_constants() {
    same!(KNOWN, 8);
}
