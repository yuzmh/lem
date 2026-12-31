// Floats as texts: the shortest one that reads back as the same number, by integers alone.
//
// This is Schubfach by Raffaello Giulietti. It multiplies the float and the middles to both of its
// neighbours by a power of ten, so that a decimal digit or two is all that is left to choose.

use fmt::{digits, Buf, Write};

// 10^-292, 10^-265 and so on up to 10^302: their first 128 bits, rounded up.
const POWERS: [u128; 23] = [
    0xff77b1fcbebcdc4f25e8e89c13bb0f7b,
    0xce5d73ff402d98e3fb0a3d212dc81290,
    0xa6b34ad8c9dfc06ff42faa48c0ea481f,
    0x86a8d39ef77164bcae5dff9c02033198,
    0xd98ddaee19068c763badd624dd9b0958,
    0xafbd2350644eeacfe5d1929ef90898fb,
    0x8df5efabc5979c8fca8d3ffa1ef463c2,
    0xe55990879ddcaabdcc420a6a101d0516,
    0xb94470938fa89bcef808e40e8d5b3e6a,
    0x95a8637627989aaddde7001379a44aa9,
    0xf1c90080baf72cb15324c68b12dd6339,
    0xc3500000000000000000000000000000,
    0x9dc5ada82b70b59df020000000000000,
    0xfee50b7025c36a0802f236d04753d5b5,
    0xcde6fd5e09abcf26ed4c0226b55e6f87,
    0xa6539930bf6bff4584db8346b786151d,
    0x865b86925b9bc5c20b8a2392ba45a9b3,
    0xd910f7ff28069da41b2ba1518094da05,
    0xaf58416654a6babb387ac8d1970027b3,
    0x8da471a9de737e245ceaecfed289e5d3,
    0xe4d5e82392a405150fabaf3feaa5334b,
    0xb8da1662e7b00a173d6a751f3b936244,
    0x95527a5202df0ccb0f37801e0c43ebc9,
];

// The exponent of 2 in 10^e, rounded down.
const fn log2_pow10(e: i32) -> i32 {
    e * 1741647 >> 19
}

// The first 128 bits of 10^k, at most two too large: 126 would do.
fn power(k: i32) -> u128 {
    let i = (k + 292) as usize;
    let near = POWERS[i / 27];
    let more = (i % 27) as u32;

    if more == 0 {
        return near;
    }

    let mut five = 1u64;

    for _ in 0..more {
        five *= 5;
    }

    // The product has 128 bits and those of `five`, less what both begin with.
    let shift = (log2_pow10(k) - log2_pow10(k - more as i32)) as u32 - more;
    let low = (near as u64) as u128 * five as u128;
    let high = (near >> 64) as u64 as u128 * five as u128 + (low >> 64);

    (high << 64 - shift | low as u64 as u128 >> shift) + 1
}

// The upper part of `power * x`. Its last bit is also set if anything was cut off.
fn upper(power: u128, x: u64) -> u64 {
    let low = __mul_high(power as u64, x);
    let all = (power >> 64) as u64 as u128 * x as u128 + low as u128;

    (all >> 64) as u64 | (all as u64 > 1) as u64
}

// The shortest `s * 10^k` that is closer to `c * 2^q` than to any other float, and the closest of
// those. `edge` says that the float below is half as far away as the one above.
fn shortest(c: u64, q: i32, edge: bool) -> (u64, i32) {
    // Integers of up to 53 bits are what they are.
    if q <= 0 && q > -64 && c & (1u64 << -q as u32) - 1 == 0 {
        return (c >> -q as u32, 0);
    }

    let k = q * 1262611 - (if edge { 524031 } else { 0 }) >> 22;
    let by = power(-k);
    let shift = (q + log2_pow10(-k) + 1) as u32;

    // Four times the number, and the middles below and above it. An even float also gets what
    // lies exactly in the middle.
    let odd = c & 1;
    let x = upper(by, 4 * c << shift);
    let low = upper(by, 4 * c - 2 + edge as u64 << shift) + odd;
    let high = upper(by, 4 * c + 2 << shift) - odd;
    let s = x / 4;

    // One digit less, if only one of the two next to the number is inside.
    let tens = s / 10;
    let below = low <= 40 * tens;
    let above = 40 * tens + 40 <= high;

    if s >= 10 && below != above {
        return (tens + above as u64, k + 1);
    }

    let below = low <= 4 * s;
    let above = 4 * s + 4 <= high;

    if below != above {
        return (s + above as u64, k);
    }

    // The closer one, or the even one.
    let middle = 4 * s + 2;

    (s + (x > middle || x == middle && s & 1 == 1) as u64, k)
}

// Writes the float with these bits, of which `mant` are the fraction and `exp` the exponent.
fn shown<W: Write>(to: &mut W, bits: u64, mant: u32, exp: u32) {
    let fraction = bits & (1u64 << mant) - 1;
    let most = (1u64 << exp) - 1;
    let e = bits >> mant & most;

    if e == most && fraction != 0 {
        to.write("nan");
        return;
    }

    // No text is longer than `-1.2345678901234567e-300`, or 21 digits and a sign.
    let mut out = Buf::<32>::new();

    if bits >> mant + exp & 1 == 1 {
        out.write("-");
    }

    if e == most {
        out.write("inf");
        to.write(out.text());
        return;
    }

    let least = 1 - (most >> 1) as i32 - mant as i32;
    let (s, k) = if e == 0 && fraction == 0 {
        (0u64, 0)
    } else if e == 0 {
        shortest(fraction, least, false)
    } else {
        shortest(fraction | 1u64 << mant, least + e as i32 - 1, fraction == 0 && e > 1)
    };

    let mut text = [0u8; 21];
    let from = digits(&mut text, s);
    let mut end = 21usize;

    while end > from + 1 && text[end - 1] == '0' {
        end -= 1;
    }

    let all: &str = #[unsafe(mem)] __text(&text[from..end]);
    // The power of ten of the first digit.
    let first = k + 20 - from as i32;

    if first < -4 || first >= 21 {
        out.write(all.sub(0, 1));

        if all.len() > 1 {
            out.write(".");
            out.write(all.sub(1, all.len()));
        }

        out.write(if first < 0 { "e-" } else { "e+" });
        first.abs().debug(&mut out);
    } else if first < 0 {
        out.write("0.000".sub(0, (1 - first) as usize));
        out.write(all);
    } else if all.len() <= first as usize + 1 {
        out.write(all);
        out.write("00000000000000000000".sub(0, first as usize + 1 - all.len()));
    } else {
        out.write(all.sub(0, first as usize + 1));
        out.write(".");
        out.write(all.sub(first as usize + 1, all.len()));
    }

    to.write(out.text());
}

impl Debug for f32 {
    fn debug<W: Write>(&self, to: &mut W) {
        shown(to, __bits::<u32>(*self) as u64, 23, 8);
    }
}

// An `f16` is exact as an `f64`. An `f80` or `f128` is rounded to one first.
impl Debug for float {
    fn debug<W: Write>(&self, to: &mut W) {
        shown(to, __bits::<u64>(*self as f64), 52, 11);
    }
}
