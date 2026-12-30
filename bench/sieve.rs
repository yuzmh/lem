// Counts the primes below 30 million with one byte for each number.

const N: usize = 30_000_000;

fn sieve(a: &mut [u8]) -> usize {
    let n = a.len();
    let mut i = 2;

    while i * i < n {
        if a[i] != 0 {
            let mut k = i * i;

            while k < n {
                a[k] = 0;
                k += i;
            }
        }

        i += 1;
    }

    a[2..].iter().map(|&x| x as usize).sum()
}

fn main() {
    let mut a = vec![1u8; N];

    std::process::exit((sieve(&mut a) != 1857859) as i32);
}
