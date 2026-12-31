// The shortest digits of a float that read back as the same number, by the algorithm Schubfach
// of Raffaello Giulietti, with a small table of powers of ten.

use fmt::decimal;

// Writes the float with these parts to `to`, and returns how many bytes that takes. `bits` is
// the size of the fraction, 23 for `f32` and 52 for `f64`.
pub fn write(fraction: u64, exponent: u32, minus: bool, bits: u32, to: &mut [u8; 32]) -> usize {
    let top = if bits == 23 { 0xffu32 } else { 0x7ff };
    let mut n = 0usize;

    if exponent == top && fraction != 0 {
        return put(to, 0, "nan");
    }

    if minus {
        n = put(to, n, "-");
    }

    if exponent == top {
        return put(to, n, "inf");
    }

    if exponent == 0 && fraction == 0 {
        return put(to, n, "0");
    }

    let (mut digits, mut power) = shortest(fraction, exponent, bits);

    while digits % 10 == 0 {
        digits = digits / 10;
        power = power +% 1;
    }

    let mut all = [0u8; 20];
    let at = decimal(digits, &mut all);
    let count = (20 - at) as i32;

    layout(to, n, &all, at, count, power)
}

// Writes the digits `all[at..20]`, of which the last one counts `10^power`.
fn layout(
    to: &mut [u8; 32],
    start: usize,
    all: &[u8; 20],
    at: usize,
    count: i32,
    power: i32,
) -> usize {
    let first = count +% power -% 1;
    let mut n = start;

    if first >= -4 && first < 21 {
        if first < 0 {
            n = put(to, n, "0.");

            for _ in 0..(-1 -% first) {
                n = put(to, n, "0");
            }
        }

        for i in 0..count {
            if i == first +% 1 && i > 0 {
                n = put(to, n, ".");
            }

            to[n & 31] = all[(at + i as usize) % 20];
            n += 1;
        }

        for _ in 0..power {
            n = put(to, n, "0");
        }

        return n;
    }

    for i in 0..count {
        if i == 1 {
            n = put(to, n, ".");
        }

        to[n & 31] = all[(at + i as usize) % 20];
        n += 1;
    }

    n = put(to, n, if first < 0 { "e-" } else { "e+" });

    let size = first.abs() as u64;

    if size < 10 {
        n = put(to, n, "0");
    }

    let mut text = [0u8; 20];
    let from = decimal(size, &mut text);

    for i in from..20 {
        to[n & 31] = text[i];
        n += 1;
    }

    n
}

fn put(to: &mut [u8; 32], at: usize, text: &str) -> usize {
    let mut n = at;

    for x in text.bytes() {
        to[n & 31] = *x;
        n += 1;
    }

    n
}

// Returns digits and a power of ten for a finite float above zero.
fn shortest(fraction: u64, exponent: u32, bits: u32) -> (u64, i32) {
    let bias = if bits == 23 { 127 } else { 1023 };
    let hidden = 1u64 << (bits & 63);
    let c = if exponent == 0 {
        fraction
    } else {
        fraction | hidden
    };
    let q = (exponent.max(1) as i64) -% bias -% bits as i64;

    // The bounds of the numbers that read back as this one, times four.
    let out = c & 1;
    let cb = c << 2;
    let cbr = cb +% 2;
    let regular = c != hidden || exponent <= 1;
    let cbl = if regular { cb -% 2 } else { cb -% 1 };

    let k = if regular {
        q *% 661971961083 >> 41
    } else {
        (q *% 661971961083 -% 274743187321) >> 41
    };

    let h = (q +% (-k *% 913124641741 >> 38) +% 2) as u32 & 63;
    let (high, low) = power(-k);
    let vb = scaled(high, low, cb << h);
    let vbl = scaled(high, low, cbl << h) +% out;
    let vbr = scaled(high, low, cbr << h);
    let s = vb >> 2;

    // One digit less, if a number with it is within the bounds.
    if s >= 10 {
        let below = s / 10 *% 10;
        let above = below +% 10;
        let low_in = vbl <= below << 2;
        let high_in = (above << 2) +% out <= vbr;

        if low_in != high_in {
            return (if low_in { below } else { above }, k as i32);
        }
    }

    let t = s +% 1;
    let low_in = vbl <= s << 2;
    let high_in = (t << 2) +% out <= vbr;

    if low_in != high_in {
        return (if low_in { s } else { t }, k as i32);
    }

    // Both are: take the closer one, and the even one in the middle.
    let middle = (s +% t) << 1;
    let takes = vb < middle || vb == middle && s & 1 == 0;

    (if takes { s } else { t }, k as i32)
}

// The high and the low half of a product of 128 bits.
#[when(word == "64")]
#[inline]
pub fn product(a: u64, b: u64) -> (u64, u64) {
    let p = (a as u128) *% (b as u128);

    ((p >> 64) as u64, p as u64)
}

// The same by halves, where 128 bits would need a library. In a function of its own, LLVM does
// not see that it could be one product of 128 bits.
#[when(word == "32")]
#[inline(never)]
pub fn product(a: u64, b: u64) -> (u64, u64) {
    let (a1, a0) = (a >> 32, a & 0xffffffff);
    let (b1, b0) = (b >> 32, b & 0xffffffff);
    let low = a0 *% b0;
    let mid = a1 *% b0 +% (low >> 32);
    let other = a0 *% b1 +% (mid & 0xffffffff);

    (
        a1 *% b1 +% (mid >> 32) +% (other >> 32),
        other << 32 | low & 0xffffffff,
    )
}

// The product of `g`, which is `high << 63 | low`, and `x`, without its last 127 bits. The last
// bit of the result tells whether something was lost.
fn scaled(high: u64, low: u64, x: u64) -> u64 {
    let mask = 0x7fffffffffffffffu64;
    let (x1, _) = product(low, x);
    let (y1, y0) = product(high, x);
    let z = (y0 >> 1) +% x1;
    let all = y1 +% (z >> 63);

    all | ((z & mask) +% mask) >> 63
}

// The first 126 bits of `10^e`, plus 1, in two parts of 63 bits.
pub fn power(e: i64) -> (u64, u64) {
    let n = (e +% 351) as usize;
    let i = n / 27;
    let five = FIVES[n % 27];

    // The product of both halves of the base has three words: `a1`, `a0` and `low`.
    let (carry, low) = product(BASELOW[i], five);
    let (mut a1, mut a0) = product(BASEHIGH[i], five);

    a0 = a0 +% carry;

    if a0 < carry {
        a1 = a1 +% 1;
    }

    // Its first 126 bits. The shift is from 2 to 62.
    let zeros = if a1 != 0 {
        a1.leading_zeros()
    } else {
        64 +% a0.leading_zeros()
    };
    let shift = (66 -% zeros) & 63;
    let up = (64 -% shift) & 63;
    let g1 = a1 << up | a0 >> shift;
    let g0 = a0 << up | low >> shift;
    let exact = g0 +% 1 +% (EXTRA[n / 64] >> (n % 64) as u32 & 1);
    let top = if exact < g0 { g1 +% 1 } else { g1 };

    (top << 1 | exact >> 63, exact & 0x7fffffffffffffff)
}

// 10^e is BASE[(e + 351) / 27] * 5^((e + 351) % 27), up to a factor of two, for e from -351 to
// 350. EXTRA has the bits by which this product is too small.
static BASEHIGH: [u64; 26] = [
    0x8049a4ac0c5811ae,
    0xcf42894a5dce35ea,
    0xa76c582338ed2621,
    0x873e4f75e2224e68,
    0xda7f5bf590966848,
    0xb080392cc4349dec,
    0x8e938662882af53e,
    0xe65829b3046b0afa,
    0xba121a4650e4ddeb,
    0x964e858c91ba2655,
    0xf2d56790ab41c2a2,
    0xc428d05aa4751e4c,
    0x9e74d1b791e07e48,
    0x8000000000000000,
    0xcecb8f27f4200f3a,
    0xa70c3c40a64e6c51,
    0x86f0ac99b4e8dafd,
    0xda01ee641a708de9,
    0xb01ae745b101e9e4,
    0x8e41ade9fbebc27d,
    0xe5d3ef282a242e81,
    0xb9a74a0637ce2ee1,
    0x95f83d0a1fb69cd9,
    0xf24a01a73cf2dccf,
    0xc3b8358109e84f07,
    0x9e19db92b4e31ba9,
];
static BASELOW: [u64; 26] = [
    0x205b896d777d6278,
    0x52064cac828675b9,
    0xaf2af2b80af6f24e,
    0x5a7744a6e804a291,
    0xaf39a475506a899e,
    0xbd8d794d96aacfb3,
    0x547eb47b7282ee9c,
    0x0cb4a5a3112a5112,
    0x92f34d62616ce413,
    0x3a6a07f8d510f86f,
    0xfae27299423fb9c3,
    0xaa97e14c3c26b886,
    0x775ea264cf55347d,
    0x0000000000000000,
    0x0000000000000000,
    0x999090b65f67d924,
    0x69a028bb3ded71a3,
    0xe80e6f4820cc9495,
    0x5ec05dcff72e7f8f,
    0x14588f13be847307,
    0x8f1668c8a86da5fa,
    0x6d953e2bd7173692,
    0x4abdaf101564f98e,
    0xbc633b39673c8cec,
    0x0a862f80ec4700c8,
    0x6c07a2c26a8346d1,
];
static FIVES: [u64; 27] = [
    0x1,
    0x5,
    0x19,
    0x7d,
    0x271,
    0xc35,
    0x3d09,
    0x1312d,
    0x5f5e1,
    0x1dcd65,
    0x9502f9,
    0x2e90edd,
    0xe8d4a51,
    0x48c27395,
    0x16bcc41e9,
    0x71afd498d,
    0x2386f26fc1,
    0xb1a2bc2ec5,
    0x3782dace9d9,
    0x1158e460913d,
    0x56bc75e2d631,
    0x1b1ae4d6e2ef5,
    0x878678326eac9,
    0x2a5a058fc295ed,
    0xd3c21bcecceda1,
    0x422ca8b0a00a425,
    0x14adf4b7320334b9,
];
static EXTRA: [u64; 11] = [
    0x0012204000405094,
    0x80480d88a7000400,
    0x0001021009e92320,
    0x8480000000800101,
    0x1042640000902120,
    0x0000000049031a4c,
    0x1856000000000000,
    0x1404410032818354,
    0x00504c2040000000,
    0x0000000000020000,
    0x00c8600000000000,
];
