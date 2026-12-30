use core::hash::mix;

// Fills `a` with one of several kinds of input.
fn fill(a: &mut [u32], kind: u32, seed: u64) {
    let n = a.len();

    for i in 0..n {
        a[i] = match kind {
            0 => mix(seed, i as u64) as u32,
            1 => (mix(seed, i as u64) % 4) as u32,
            2 => i as u32,
            3 => (n - i) as u32,
            4 => 7,
            // Up, then down.
            5 => i.min(n - i) as u32,
            // Sorted but for one element.
            6 => if i == n / 2 { 0 } else { i as u32 },
            _ => (i % 16) as u32,
        };
    }
}

fn count_of(a: &[u32], x: u32) -> usize {
    let mut n = 0usize;

    for y in a {
        if *y == x {
            n += 1;
        }
    }

    n
}

#[test]
fn all_kinds_of_input() {
    let mut a = [0u32; 3000];
    let mut b = [0u32; 3000];
    let sizes = [0usize, 1, 2, 3, 19, 20, 21, 22, 64, 129, 1000, 3000];

    for n in &sizes {
        for kind in 0..8 {
            fill(&mut a[..*n], kind, *n as u64);
            b[..*n].copy_from(&a[..*n]);
            a[..*n].sort();
            assert!(a[..*n].is_sorted());

            // The same elements as before.
            for i in 0..*n {
                if i % 7 == 0 {
                    same!(count_of(&a[..*n], b[i]), count_of(&b[..*n], b[i]));
                }
            }
        }
    }
}

#[test]
fn another_order() {
    let mut a = [3, 1, 4, 1, 5, 9, 2, 6];

    a.sort_by(|x, y| *x > *y);
    assert!(a == [9, 6, 5, 4, 3, 2, 1, 1]);
}

#[test]
fn values_that_are_not_copied() {
    let mut all = [Some("pear"), None, Some("apple"), Some("fig")];

    all.sort();
    assert!(all == [Some("apple"), Some("fig"), Some("pear"), None]);
}

#[test]
fn searching() {
    let a = [1, 3, 5, 7, 9];
    let none: [i32; 0] = [];

    same!(a.search(&1), Ok(0));
    same!(a.search(&9), Ok(4));
    same!(a.search(&0), Err(0));
    same!(a.search(&6), Err(3));
    same!(a.search(&10), Err(5));
    same!(none.search(&1), Err(0));
    same!(a.search_by(|x| *x / 2 <=> 2), Ok(2));
}
