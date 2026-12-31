// Parses 8 MB of words and numbers eight times, one byte after the other.

extern "C" {
    fn malloc(size: usize) -> *mut u8;
    fn free(at: *mut u8);
}

const SIZE: usize = 8_388_608;

struct Totals {
    numbers: u64,
    words: u64,
    hash: u64,
}

// Words of small letters and numbers, with blanks between them.
fn fill(a: &mut [u8]) {
    let mut x = 1u32;

    for into in a {
        x = x *% 1664525 +% 1013904223;

        let kind = x >> 28;

        *into = if kind < 3 {
            ' '
        } else if kind < 4 {
            '\n'
        } else if kind < 10 {
            '0' +% ((x >> 8) % 10) as u8
        } else {
            'a' +% ((x >> 8) % 26) as u8
        };
    }
}

fn parse(a: &[u8], seed: u64) -> Totals {
    let mut numbers = 0u64;
    let mut words = 0u64;
    let mut hash = seed;
    let mut number = 0u64;
    let mut word = false;

    for byte in a {
        let c = *byte;

        if c >= '0' && c <= '9' {
            number = number *% 10 +% (c -% '0') as u64;
        } else {
            numbers = numbers +% number;
            number = 0;
        }

        if c >= 'a' && c <= 'z' {
            hash = (hash ^ c as u64) *% 0x100000001b3;
            word = true;
        } else {
            words = words +% word as u64;
            word = false;
        }
    }

    Totals {
        numbers: numbers +% number,
        words: words +% word as u64,
        hash,
    }
}

fn main() -> i32 {
    let p = #[unsafe(ffi)]
    malloc(SIZE);

    assert!(p as usize != 0);

    let a = #[unsafe(mem)]
    __slice_mut(p, SIZE);

    fill(a);

    let mut sum = 0u64;
    let mut hash = 0u64;

    for i in 0..8 {
        let t = parse(a, hash);

        sum = sum +% t.numbers +% t.words;
        hash = t.hash;
    }

    #[unsafe(ffi)]
    free(p);

    if sum ^ hash == 0x4fd05527fcf76760 {
        0
    } else {
        1
    }
}
