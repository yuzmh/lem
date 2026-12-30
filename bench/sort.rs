// Sorts 10 million u32 with a quicksort that finishes by insertion.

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

fn sort(mut a: &mut [u32]) {
    while a.len() > 24 {
        let (middle, last) = (a.len() / 2, a.len() - 1);

        // The median of the first, middle and last element goes to the end.
        if a[middle] < a[0] {
            a.swap(middle, 0);
        }
        if a[last] < a[0] {
            a.swap(last, 0);
        }
        if a[middle] < a[last] {
            a.swap(middle, last);
        }

        let pivot = a[last];
        let mut small = 0;

        for i in 0..last {
            let x = a[i];

            a[i] = a[small];
            a[small] = x;
            small += (x < pivot) as usize;
        }

        a.swap(small, last);

        let (left, right) = a.split_at_mut(small);

        sort(&mut right[1..]);
        a = left;
    }

    insertion(a);
}

fn main() {
    let mut x = 1u32;
    let mut a: Vec<u32> = (0..N)
        .map(|_| {
            x ^= x << 13;
            x ^= x >> 17;
            x ^= x << 5;
            x
        })
        .collect();
    let total = |a: &[u32]| a.iter().map(|&x| x as u64).sum::<u64>();
    let before = total(&a);

    sort(&mut a);

    let sorted = a.windows(2).all(|w| w[0] <= w[1]);

    std::process::exit(!(sorted && total(&a) == before) as i32);
}
