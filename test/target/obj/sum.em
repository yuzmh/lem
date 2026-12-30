struct Pair { a: u16, b: u64 }

static NUMBERS: [u32; 3] = [1, 2, 3];
static NAMES: [&str; 2] = ["one", "two"];

#[expose]
fn sum(n: u32, p: &Pair) -> u64 {
    let mut all = p.a as u64 + p.b;

    for i in 0..n { all += NUMBERS[i as usize % 3] as u64; }

    all + NAMES[n as usize % 2].len() as u64
}
