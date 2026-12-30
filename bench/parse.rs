// Parses 8 MB of words and numbers eight times, one byte after the other.

const SIZE: usize = 8 * 1024 * 1024;

struct Totals {
    numbers: u64,
    words: u64,
    hash: u64,
}

// Words of small letters and numbers, with blanks between them.
fn fill(a: &mut [u8]) {
    let mut x = 1u32;

    for into in a {
        x = x.wrapping_mul(1_664_525).wrapping_add(1_013_904_223);

        *into = match x >> 28 {
            0..=2 => b' ',
            3 => b'\n',
            4..=9 => b'0' + ((x >> 8) % 10) as u8,
            _ => b'a' + ((x >> 8) % 26) as u8,
        };
    }
}

fn parse(a: &[u8], seed: u64) -> Totals {
    let mut t = Totals {
        numbers: 0,
        words: 0,
        hash: seed,
    };
    let mut number = 0u64;
    let mut word = false;

    for &c in a {
        if c.is_ascii_digit() {
            number = number.wrapping_mul(10).wrapping_add((c - b'0') as u64);
        } else {
            t.numbers = t.numbers.wrapping_add(number);
            number = 0;
        }

        if c.is_ascii_lowercase() {
            t.hash = (t.hash ^ c as u64).wrapping_mul(0x100_0000_01b3);
            word = true;
        } else {
            t.words += word as u64;
            word = false;
        }
    }

    t.numbers = t.numbers.wrapping_add(number);
    t.words += word as u64;

    t
}

fn main() {
    let mut a = vec![0; SIZE];

    fill(&mut a);

    let (mut sum, mut hash) = (0u64, 0);

    for _ in 0..8 {
        let t = parse(&a, hash);

        sum = sum.wrapping_add(t.numbers).wrapping_add(t.words);
        hash = t.hash;
    }

    std::process::exit(((sum ^ hash) != 0x4fd05527fcf76760) as i32);
}
