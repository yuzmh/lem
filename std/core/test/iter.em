fn upto(n: u32) -> gen<u32> {
    for i in 0..n {
        yield i;
    }
}

#[test]
fn mapping_and_filtering() {
    let tens = iter::map(upto(6), |x: u32| x * 10);
    let large = iter::filter(tens, |x: u32| x > 20);

    same!(120u32, iter::sum(large));
}

#[test]
fn ranges_work_as_well() {
    same!(10u64, iter::sum(iter::map(1..5u32, |x: u32| x as u64)));
    same!(iter::count(3..9), 6);
}

#[test]
fn folding() {
    same!(
        iter::fold(upto(4), 0u64, |a: u64, x: u32| a * 10 + x as u64),
        123
    );
}

#[test]
fn asking_for_one_or_all() {
    assert!(iter::any(upto(4), |x: u32| x == 3));
    assert!(!iter::any(upto(0), |x: u32| true));
    assert!(iter::all(upto(4), |x: u32| x < 4));
    assert!(!iter::all(upto(4), |x: u32| x < 3));
}

#[test]
fn collecting_stops_when_full() {
    let mut a = [0u32; 3];

    same!(iter::collect(upto(10), &mut a), 3);
    same!(a, [0, 1, 2]);
    same!(iter::collect(upto(2), &mut a), 2);

    let mut none: [u32; 0] = [];

    same!(iter::collect(upto(2), &mut none), 0);
}
