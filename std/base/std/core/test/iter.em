use core::iter;

#[test]
fn chains_compute_when_asked() {
    let a = [1u32, 2, 3, 4, 5];
    let odd = iter::filter(&a, |x| **x % 2 == 1);

    same!(iter::sum(iter::map(odd, |x| *x * 10)), 90);
    same!(iter::fold(0u32..5, 1u32, |so, x| so * (x + 1)), 120);
    same!(iter::count(0..7), 7);
}

#[test]
fn questions_stop_early() {
    assert!(iter::any(0..10, |x| x == 3) && !iter::any(0..10, |x| x > 9));
    assert!(iter::all(0..10, |x| x < 10) && !iter::all(0..10, |x| x < 5));
    assert!(iter::all(0..0, |x| false));
}
