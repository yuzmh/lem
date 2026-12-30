fn sieve(a: &mut [u8]) -> u64 {
    let n = a.len();
    for x in a.iter_mut() { *x = 1; }
    let (mut i, mut count) = (2usize, 0u64);
    while i < n {
        if a[i] == 1 {
            count += 1;
            let mut k = i.wrapping_mul(i);
            while k < n { a[k] = 0; k += i; }
        }
        i += 1;
    }
    count
}
fn main() { let mut a = vec![0u8; 40_000_000]; std::process::exit((sieve(&mut a) != 2433654) as i32); }
