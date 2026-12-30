// Counts the primes below 40 million, with one byte for each number.

extern "C" {
    fn malloc(n: usize) -> *mut u8;
}

fn sieve(a: &mut [u8]) -> u64 {
    let n = a.len();

    for x in &mut *a {
        *x = 1;
    }

    let mut i = 2usize;
    let mut count = 0u64;

    while i < n {
        if a[i] == 1 {
            count += 1;

            let mut k = i *% i;

            while k < n {
                a[k] = 0;
                k += i;
            }
        }

        i += 1;
    }

    count
}

fn main() -> i32 {
    let n = 40_000_000usize;
    let a = #[unsafe(mem)]
    slice_mut(
        #[unsafe(ffi)]
        malloc(n),
        n,
    );

    if sieve(a) == 2433654 {
        0
    } else {
        1
    }
}
