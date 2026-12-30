// Inserts 2 million keys into an open hash table and looks up 4 million.

extern "C" {
    fn calloc(n: usize, size: usize) -> *mut u8;
    fn free(at: *mut u8);
}

const BITS: u32 = 22;
const INSERTS: u64 = 2_000_000;
const SLOTS: usize = 4_194_304;

struct Slot {
    key: u64,
    value: u64,
}

struct Table {
    at: [Slot; SLOTS],
}

fn next(mut x: u64) -> u64 {
    x ^= x << 13;
    x ^= x >> 7;
    x ^ x << 17
}

fn find(t: &Table, key: u64) -> usize {
    let mut at = (key *% 0x9e3779b97f4a7c15 >> (64 - BITS)) as usize;

    loop {
        let found = t.at[at % SLOTS].key;

        if found == 0 || found == key {
            return at % SLOTS;
        }

        at = at +% 1;
    }
}

fn main() -> i32 {
    let p = #[unsafe(ffi)]
    calloc(1, size_of::<Table>());

    assert!(p as usize != 0);

    let t = #[unsafe(mem)]
    &mut *(p as *mut Table);
    let mut x = 1u64;

    for i in 0..INSERTS {
        x = next(x);

        let at = find(t, x);

        t.at[at % SLOTS].key = x;
        t.at[at % SLOTS].value = i;
    }

    let mut sum = 0u64;

    x = 1;

    // Every second lookup is of a key that is not there.
    for i in 0..2 * INSERTS {
        x = next(x);
        sum = sum +% t.at[find(t, x) % SLOTS].value;
    }

    #[unsafe(ffi)]
    free(p);

    if sum == 1_999_999_000_000 {
        0
    } else {
        1
    }
}
