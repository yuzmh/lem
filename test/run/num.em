// Integers and floats of all sizes.

#![enable(f16, f128)]

#[test]
fn arithmetic() {
    assert!(7 / 2 == 3);
    assert!(-7 / 2 == -3);
    assert!(-7 % 3 == -1);
    assert!(1 + 2 * 3 == 7);
    assert!((1 << 4) | 3 == 19);
    assert!(0xffu8 +% 1 == 0);
    assert!(0u8 -% 1 == 255);
    assert!(200u8 *% 2 == 144);
    assert!(!0u8 == 255);
    assert!(-128i8 as u8 == 128);
    assert!(300u16 as u8 == 44);
    assert!(-1i32 as u64 == 0xffff_ffff_ffff_ffff);
    assert!(3.99 as i32 == 3);
    assert!(1e20 as i32 == 2147483647);
    assert!(-1.0 as u8 == 0);
    assert!('a' == 97);
    assert!(true as u8 == 1);
    assert!(-8i32 >> 1 == -4);
}

#[test]
fn wide() {
    let a: u128 = 0xffff_ffff_ffff_ffff_ffff;
    let b = a * 3 / 7;

    assert!(b == 518_111_065_549_126_789_159_789);
    assert!(a % 10 == 5);

    let c: i128 = -170141183460469231731687303715884105728;

    assert!(c < 0);
    assert!(c + 1 == -170141183460469231731687303715884105727);
}

#[inline(never)]
fn some(n: u8) -> u8 {
    n
}

#[test(panic)]
fn overflow() {
    let x = some(255) + 1;
}

#[test(panic)]
fn zero() {
    assert!(10 / some(0) == 0);
}

#[test(panic)]
fn negative() {
    let x = -(some(128) as i8);
}

fn half(x: f16) -> f16 {
    x / 2.0
}

// A compiler on a Mac with ARM cannot compute with f128: see doc/limits.md.
#[when(!(apple && arch == "aarch64"))]
#[test]
fn wide_quotient() {
    assert!((1.0f128 / 3.0) as f64 == 1.0 / 3.0);
}

#[test]
fn widths() {
    assert!(half(3.0) == 1.5);
    assert!(0.1f32 as f64 != 0.1);
    assert!(7.5 % 2.0 == 1.5);
    assert!(-(1.5) < 0.0);
}

#[when(arch == "x86_64" || arch == "x86")]
#[enable(f80)]
#[test]
fn widest() {
    assert!(1.0f80 / 3.0 != 0.333);
}

#[when(!(apple && arch == "aarch64"))]
const THIRD: f128 = 1.0 / 3.0;

#[when(!(apple && arch == "aarch64"))]
#[test]
fn constant() {
    let x: f128 = 3.0;

    assert!(THIRD == 1.0 / x);
}

// A literal has all the digits of its type, whatever the compiler was built with.
#[test]
fn digits() {
    let ten: f128 = 10.0;
    let tenth: f128 = 0.1;
    let large: f128 = 1e30;

    assert!(tenth == 1.0 / ten);
    assert!(large == ten * ten * ten * ten * ten * ten * ten * ten * ten * ten * ten * ten * ten
        * ten * ten * ten * ten * ten * ten * ten * ten * ten * ten * ten * ten * ten * ten * ten
        * ten * ten);
}

#[test]
fn wraps() {
    let mut a = 250u8;
    a +%= 10;
    assert!(a == 4);
    a -%= 5;
    assert!(a == 255);
    a *%= 2;
    assert!(a == 254);
}
