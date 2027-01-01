struct Pair { a: u16, b: u64 }

static NUMBERS: [u32; 3] = [1, 2, 3];
static NAMES: [&str; 2] = ["one", "two"];

#[expose]
fn sum(n: u32, p: &Pair) -> u64 {
    let mut all = p.a as u64 + p.b;

    for i in 0..n { all += NUMBERS[i as usize % 3] as u64; }

    all + NAMES[n as usize % 2].len() as u64
}

// What not each processor can do by itself.
#[expose]
pub fn bits(x: u32, y: u64) -> u64 {
    let (sum, over) = __mul_over(x, 7);
    let odd = __pext(y, 99) ^ __pdep(y, 99) ^ __clmul(y, y) ^ __mul_high(y, y);
    let most = __mul_sat(x, x) ^ __shl_sat(x, x) ^ __pext(x, 99);
    let all = odd as u32 ^ most ^ __clz(x) + __ctz(y) + __popcnt(y) + __rotl(__bswap(x), 5);

    __bitrev(y) ^ __add_sat(y, 9) ^ (all as u64 & 1) ^ if over { 1 } else { sum as u64 }
}

#[expose]
pub fn floats(x: f32, y: f64) -> f64 {
    __floor(x) as f64 + __ceil(y) + __round(x) as f64 + __trunc(__abs(y)) + __even(__sign(y, 1.0))
}
