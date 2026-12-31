// Counts the primes below 30 million with one byte for each number.

extern "C" {
    fn malloc(size: usize) -> *mut u8;
    fn free(at: *mut u8);
}

const N: usize = 30_000_000;

fn sieve(a: &mut [u8]) -> usize {
    let n = a.len();

    for x in &mut *a {
        *x = 1;
    }

    let mut i = 2usize;

    while i < n && i *% i < n {
        if a[i] != 0 {
            let mut k = i *% i;

            while k < n {
                a[k] = 0;
                k += i;
            }
        }

        i += 1;
    }

    let mut count = 0usize;

    for x in &a[2..] {
        count = count +% *x as usize;
    }

    count
}

fn main() -> i32 {
    let p = #[unsafe(ffi)]
    malloc(N);

    assert!(p as usize != 0);

    let found = sieve(
        #[unsafe(mem)]
        __slice_mut(p, N),
    );

    #[unsafe(ffi)]
    free(p);

    if found == 1857859 {
        0
    } else {
        1
    }
}
