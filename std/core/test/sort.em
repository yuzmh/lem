fn random(i: u64) -> u64 {
    let x = i *% 0x9e3779b97f4a7c15;

    (x ^ x >> 29) *% 0xbf58476d1ce4e5b9 >> 7
}

// Fills the start of `a` with one of several kinds of input.
fn fill(a: &mut [u32], kind: u32, seed: u64) {
    let n = a.len();

    for i in 0..n {
        a[i] = match kind {
            0 => random(seed + i as u64) as u32,
            1 => (random(seed + i as u64) % 4) as u32,
            2 => i as u32,
            3 => (n - i) as u32,
            4 => 7,
            // Up, then down.
            5 => i.min(n - i) as u32,
            // Sorted but for one element.
            6 => {
                if i == n / 2 {
                    0
                } else {
                    i as u32
                }
            },
            _ => (i % 16) as u32,
        };
    }
}

// The sum and another mix of all elements, which no order changes.
fn contents(a: &[u32]) -> (u64, u64) {
    let mut sum = 0u64;
    let mut mixed = 0u64;

    for x in a {
        sum = sum +% *x as u64;
        mixed = mixed +% hash::mix(1, *x as u64);
    }

    (sum, mixed)
}

fn check(n: usize, kind: u32) {
    let mut all = [0u32; 3000];
    let a = &mut all[0..n];

    fill(a, kind, n as u64);

    let before = contents(a);

    sort::sort(a);

    assert!(sort::issorted(a));
    same!(contents(a), before);
}

#[test]
fn every_kind_of_input_in_every_small_size() {
    for n in 0..70usize {
        for kind in 0..8u32 {
            check(n, kind);
        }
    }
}

#[test]
fn every_kind_of_input_in_large_sizes() {
    for kind in 0..8u32 {
        check(127, kind);
        check(128, kind);
        check(129, kind);
        check(1000, kind);
        check(3000, kind);
    }
}

#[test]
fn an_order_of_ones_own() {
    let mut a = [3u32, 1, 4, 1, 5, 9, 2, 6];

    sort::sortby(&mut a, |x: &u32, y: &u32| *x > *y);

    same!(a, [9, 6, 5, 4, 3, 2, 1, 1]);
}

#[test]
fn a_function_that_is_no_order_does_no_harm() {
    let mut a = [0u32; 500];

    fill(&mut a, 0, 3);

    let before = contents(&a);

    sort::sortby(&mut a, |x: &u32, y: &u32| true);
    same!(contents(&a), before);
    sort::sortby(&mut a, |x: &u32, y: &u32| (*x ^ *y) % 3 == 0);
    same!(contents(&a), before);
}

#[test]
fn texts_sort_by_their_bytes() {
    let mut a = ["pear", "apple", "fig", "apple"];

    sort::sort(&mut a);

    same!(a, ["apple", "apple", "fig", "pear"]);
}

struct Counter {
    at: *mut u32,
}

impl Drop for Counter {
    fn drop(&mut self) {
        #[unsafe(mem)]
        {
            *self.at += 1;
        }
    }
}

#[test]
fn sorting_ends_no_value_twice() {
    let mut dropped = 0u32;

    {
        let at = &mut dropped as *mut u32;
        let mut a = [
            (3u32, Counter { at }),
            (1, Counter { at }),
            (2, Counter { at }),
        ];

        sort::sortby(&mut a, |x: &(u32, Counter), y: &(u32, Counter)| x.0 < y.0);
        assert!(a[0].0 == 1);
        assert!(a[2].0 == 3);
    }

    same!(dropped, 3);
}

#[test]
fn searching_a_sorted_slice() {
    let a = [1u32, 3, 5, 7];

    same!(sort::search(&a, &5), Ok(2));
    same!(sort::search(&a, &0), Err(0));
    same!(sort::search(&a, &4), Err(2));
    same!(sort::search(&a, &8), Err(4));
    same!(sort::search(&a[0..0], &1), Err(0));
}

#[test]
fn searching_with_a_comparison() {
    let a = [(1u32, 2u32), (4, 3), (9, 4)];

    same!(sort::searchby(&a, |x: &(u32, u32)| x.0 <=> 4), Ok(1));
}
