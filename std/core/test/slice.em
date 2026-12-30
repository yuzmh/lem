#[test]
fn ends_of_a_slice() {
    let a = [1u32, 2, 3];
    let none: [u32; 0] = [];

    same!(slice::first(&a), Some(&1));
    same!(slice::last(&a), Some(&3));
    assert!(slice::first(&none).isnone());
    assert!(slice::last(&none).isnone());
}

#[test]
fn elements_that_may_be_missing() {
    let mut a = [1u32, 2, 3];

    same!(slice::get(&a, 2), Some(&3));
    assert!(slice::get(&a, 3).isnone());

    if let Some(x) = slice::getmut(&mut a, 0) {
        *x = 9;
    }

    same!(a[0], 9);
}

#[test]
fn splitting_at_a_place() {
    let mut a = [1u32, 2, 3];
    let (left, right) = slice::splitat(&a, 1);

    same!(left.len(), 1);
    same!(left[0], 1);
    same!(right.len(), 2);
    same!(right[1], 3);

    let (front, back) = slice::splitatmut(&mut a, 2);

    front[0] = back[0];
    same!(a, [3, 2, 3]);
}

#[test]
fn chunks_and_windows() {
    let a = [1u32, 2, 3, 4, 5];
    let mut sums = 0u32;

    for c in slice::chunks(&a, 2) {
        sums = sums * 10 + c.len() as u32;
    }

    same!(sums, 221);

    let mut firsts = 0u32;

    for w in slice::windows(&a, 4) {
        firsts = firsts * 10 + w[0];
    }

    same!(firsts, 12);
}

#[test]
fn windows_wider_than_the_slice() {
    let a = [1u32];

    for _ in slice::windows(&a, 2) {
        panic!();
    }
}

#[test]
fn backwards() {
    let a = [1u32, 2, 3];
    let mut n = 0u32;

    for x in slice::reversed(&a) {
        n = n * 10 + *x;
    }

    same!(n, 321);
}

#[test]
fn finding_elements() {
    let a = [5u32, 7, 5];

    same!(slice::find(&a, &5), Some(0));
    same!(slice::rfind(&a, &5), Some(2));
    same!(slice::find(&a, &6), None);
    assert!(slice::contains(&a, &7));
    same!(slice::position(&a, |x: &u32| *x > 5), Some(1));
    same!(slice::count(&a, |x: &u32| *x == 5), 2);
}

#[test]
fn beginnings_and_ends() {
    let a = [1u32, 2, 3];

    assert!(slice::startswith(&a, &[1, 2]));
    assert!(slice::endswith(&a, &[2, 3]));
    assert!(!slice::startswith(&a, &[2]));
    assert!(!slice::endswith(&a, &[1, 2, 3, 4]));
}

#[test]
fn smallest_and_largest() {
    let a = [(2u32, 0u32), (1, 1), (2, 2), (1, 3)];
    let none: [u32; 0] = [];

    same!(slice::min(&a), Some(&(1, 1)));
    same!(slice::max(&a), Some(&(2, 2)));
    assert!(slice::max(&none).isnone());
}

#[test]
fn filling_and_copying() {
    let mut a = [0u32; 4];

    slice::fill(&mut a, 7);
    same!(a, [7, 7, 7, 7]);
    slice::copyfrom(&mut a, &[1, 2, 3, 4]);
    same!(a, [1, 2, 3, 4]);
}

#[test]
fn reordering() {
    let mut a = [1u32, 2, 3, 4, 5];

    slice::swap(&mut a, 0, 4);
    same!(a, [5, 2, 3, 4, 1]);
    slice::reverse(&mut a);
    same!(a, [1, 4, 3, 2, 5]);
    slice::rotate(&mut a, 2);
    same!(a, [3, 2, 5, 1, 4]);
    slice::rotate(&mut a, 5);
    same!(a, [3, 2, 5, 1, 4]);
}
