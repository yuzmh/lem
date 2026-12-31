// Sorts 10 million u32 with a quicksort that finishes by insertion.

extern "C" {
    fn malloc(size: usize) -> *mut u8;
    fn free(at: *mut u8);
}

const N: usize = 10_000_000;

fn insertion(a: &mut [u32]) {
    for i in 1..a.len() {
        let x = a[i];
        let mut k = i;

        while k > 0 && a[k - 1] > x {
            a[k] = a[k - 1];
            k -= 1;
        }

        a[k] = x;
    }
}

fn swap(a: &mut [u32], i: usize, j: usize) {
    let x = a[i];

    a[i] = a[j];
    a[j] = x;
}

fn sort(a: &mut [u32]) {
    let n = a.len();

    if n <= 24 {
        insertion(a);
        return;
    }

    let middle = n / 2;
    let last = n - 1;

    // The median of the first, middle and last element goes to the end.
    if a[middle] < a[0] {
        swap(a, middle, 0);
    }
    if a[last] < a[0] {
        swap(a, last, 0);
    }
    if a[middle] < a[last] {
        swap(a, middle, last);
    }

    let pivot = a[last];
    let mut small = 0usize;

    for i in 0..last {
        let x = a[i];

        a[i] = a[small];
        a[small] = x;
        small += (x < pivot) as usize;
    }

    swap(a, small, last);
    sort(&mut a[..small]);
    sort(&mut a[small + 1..]);
}

fn total(a: &[u32]) -> u64 {
    let mut sum = 0u64;

    for x in a {
        sum = sum +% *x as u64;
    }

    sum
}

fn main() -> i32 {
    let p = #[unsafe(ffi)]
    malloc(N * 4);

    assert!(p as usize != 0);

    let a = #[unsafe(mem)]
    __slice_mut(p as *mut u32, N);
    let mut x = 1u32;

    for into in &mut *a {
        x ^= x << 13;
        x ^= x >> 17;
        x ^= x << 5;
        *into = x;
    }

    let before = total(a);

    sort(a);

    let mut wrong = total(a) != before;

    for i in 1..a.len() {
        wrong = wrong || a[i - 1] > a[i];
    }

    #[unsafe(ffi)]
    free(p);

    wrong as i32
}
