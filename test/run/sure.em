// What the proofs know of numbers goes to LLVM, which makes wrong code if it is
// wrong. So each function is compared with the same one that knows nothing.

type Low = u8 where self < 100;

#[derive(Copy)]
enum Part {
    Small(Low),
    First,
    Second,
    Third,
}

macro all(a: Expr, b: Expr, c: Expr) -> Expr {
    quote {
        {
            let mut n = $c as i64 +% $a as i64;

            n = n *% 31 +% ($a +% i32::MAX) as i64;
            n = n *% 31 +% ($a as u32 *% 2) as i64;
            n = n *% 31 +% ($a / 2) as i64;
            n = n *% 31 +% ($b / 3) as i64;
            n = n *% 31 +% ($b % 7) as i64;
            n = n *% 31 +% ($b >> 1) as i64;
            n = n *% 31 +% ($b -% $a) as i64;
            n = n *% 31 +% ($a << 3) as i64;
            n = n *% 31 +% ($c << 1) as i64;
            n = n *% 31 +% $b as u8 as i64;
            n = n *% 31 +% $a as i8 as i64;
            n = n *% 31 +% $c as i8 as i64;
            n = n *% 31 +% ($c as f64 * 2.0) as i64;
            n = n *% 31 +% ($a as f64 * 2.0) as i64;
            n = n *% 31 +% ($a > $b) as i64;
            n = n *% 31 +% ($c > 127) as i64;
            n = n *% 31 +% __clz($a) as i64;
            n *% 31 +% __ctz($b) as i64
        }
    }
}

#[inline(never)]
fn unknown(a: i32, b: i32, c: u8) -> i64 {
    all!(a, b, c)
}

#[inline(never)]
fn known(a: i32, b: i32, c: u8) -> i64 {
    if a > 0 && b < 0 && b >= -100 && c >= 100 {
        return all!(a, b, c);
    }

    0
}

#[inline(never)]
fn small(a: i32, b: i32, c: u8) -> i64 {
    if a >= 0 && a <= 127 && b >= -1 && b <= 1 && c < 128 {
        return all!(a, b, c);
    }

    0
}

#[test]
fn ends_of_ranges() {
    for a in &[1, 2, 127, 128, 255, 256, i32::MAX - 1, i32::MAX] {
        for b in &[-100, -99, -7, -2, -1] {
            for c in &[100u8, 127, 128, 254, 255] {
                assert!(known(*a, *b, *c) == unknown(*a, *b, *c));
            }
        }
    }

    for a in &[0, 1, 126, 127] {
        for b in &[-1, 0, 1] {
            for c in &[0u8, 1, 127] {
                assert!(small(*a, *b, *c) == unknown(*a, *b, *c));
            }
        }
    }
}

#[inline(never)]
fn number(p: &Part) -> u32 {
    match *p {
        Part::Small(x) => x as u32,
        Part::First => 100,
        Part::Second => 200,
        Part::Third => 300,
    }
}

#[test]
fn numbers_that_a_part_never_has() {
    assert!(__size::<Part>() == 1);
    assert!(number(&Part::Small(99)) == 99 && number(&Part::Small(0)) == 0);
    assert!(number(&Part::First) == 100 && number(&Part::Second) == 200);
    assert!(number(&Part::Third) == 300);
}
