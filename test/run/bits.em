// The functions of the compiler for bits and places, computed now and when the program runs.

macro same(now: Expr, value: Expr) -> Expr {
    quote {
        {
            const NOW: i128 = $now as i128;

            assert!(NOW == $value as i128);
        }
    }
}

// Nobody can know the result before the program runs.
fn far<T>(x: T) -> T {
    core::mem::keep(x)
}

#[test]
fn moved() {
    same!(__pext(0b1011_0110u8, 0b1111_0000), 0b1011);
    same!(__pdep(0b1011u8, 0b1010_1010), 0b1000_1010);
    same!(__clmul(0b101u32, 0b11), 0b1111);
    assert!(__pext(far(0b1011_0110u8), far(0b1111_0000)) == 0b1011);
    assert!(__pext(far(0x1234_5678u32), far(0xff00_ff00)) == 0x1256);
    assert!(__pdep(far(0b1011u8), far(0b1010_1010)) == 0b1000_1010);
    assert!(__pdep(far(0x1256u64), far(0xff00_ff00)) == 0x1200_5600);
    assert!(__clmul(far(0b101u32), far(0b11)) == 0b1111);
}

#[test]
fn halves() {
    same!(__mul_high(-3i8, 100), -2);
    same!(__mul_high(200u8, 200), 156);
    assert!(__mul_high(far(-3i8), far(100)) == -2);
    assert!(__mul_high(far(200u8), far(200)) == 156);

    let most = !0u64;

    assert!(__mul_high(far(most), far(most)) == most - 1);
}

#[test]
fn closest() {
    same!(__mul_sat(-100i8, 2), -128);
    same!(__mul_sat(100i8, 2), 127);
    same!(__mul_sat(100u8, 3), 255);
    same!(__mul_sat(12u8, 3), 36);
    same!(__shl_sat(3u8, 7), 255);
    same!(__shl_sat(3u8, 2), 12);
    same!(__shl_sat(-3i8, 9), -128);
    same!(__shl_sat(0u8, 200), 0);
    same!(__shl_sat(1i16, 15), 32767);
    assert!(__mul_sat(far(-100i8), far(2)) == -128 && __mul_sat(far(-100i8), far(-2)) == 127);
    assert!(__mul_sat(far(100u8), far(3)) == 255 && __mul_sat(far(12u8), far(3)) == 36);
    assert!(__shl_sat(far(3u8), far(7)) == 255 && __shl_sat(far(3u8), far(2)) == 12);
    assert!(__shl_sat(far(-3i8), far(9)) == -128 && __shl_sat(far(0u8), far(200)) == 0);
    assert!(__shl_sat(far(1i16), far(15)) == 32767);
}

#[test]
fn signs() {
    same!(__abs(-5i32), 5);
    same!(__abs(-128i8), -128);
    assert!(__abs(far(-5i32)) == 5 && __abs(far(7u8)) == 7 && __abs(far(-2.5f64)) == 2.5);
}

struct Pair<T> {
    a: T,
    b: T,
}

#[test]
fn types() {
    assert!(__type_name::<Pair<u8>>() == "Pair<u8>" && __type_name::<&[u8]>() == "&[u8]");
    assert!(__type_id::<u8>() != __type_id::<i8>() && __type_id::<u8>() == __type_id::<u8>());
    assert!(!__needs_drop::<Pair<u8>>());
}

#[test]
fn places() {
    assert!(__line() == 81 && __column() > 1);
    assert!(__file().len() > 3);
    assert!(__caller() != 0);
}
