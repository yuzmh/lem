// Inserts 2 million keys into an open hash table and looks up 4 million.

const BITS: u32 = 22;
const INSERTS: u64 = 2_000_000;

#[derive(Clone, Copy)]
struct Slot {
    key: u64,
    value: u64,
}

fn next(mut x: u64) -> u64 {
    x ^= x << 13;
    x ^= x >> 7;
    x ^ x << 17
}

fn find(t: &[Slot; 1 << BITS], key: u64) -> usize {
    let mut at = (key.wrapping_mul(0x9e37_79b9_7f4a_7c15) >> (64 - BITS)) as usize;

    loop {
        let found = t[at % t.len()].key;

        if found == 0 || found == key {
            return at % t.len();
        }

        at += 1;
    }
}

fn main() {
    let empty = Slot { key: 0, value: 0 };
    let mut t: Box<[Slot; 1 << BITS]> = vec![empty; 1 << BITS].try_into().ok().unwrap();
    let mut x = 1;

    for i in 0..INSERTS {
        x = next(x);

        let at = find(&t, x);

        t[at] = Slot { key: x, value: i };
    }

    let mut sum = 0u64;

    x = 1;

    // Every second lookup is of a key that is not there.
    for _ in 0..2 * INSERTS {
        x = next(x);
        sum = sum.wrapping_add(t[find(&t, x)].value);
    }

    std::process::exit((sum != 1_999_999_000_000) as i32);
}
