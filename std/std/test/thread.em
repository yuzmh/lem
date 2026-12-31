use alloc::{Str, Vec};
use std::thread;

fn sum(all: &[u64]) -> u64 {
    if all.len() < 1000 {
        return all.iter().fold(0u64, |so, x| so + *x);
    }

    let (left, right) = (&all[..all.len() / 2], &all[all.len() / 2..]);
    let (a, b) = thread::both(|| sum(left), || sum(right));

    a + b
}

#[test]
fn threads_inside_threads() {
    let all = Vec::from(0..20000u64);

    same!(sum(&all), 199990000);
}

#[test]
fn both_can_change_what_is_around_them() {
    let (mut a, mut b) = (Vec::new(), 0);

    thread::both(|| a.push(1), || b += 1);
    assert!(*a == [1] && b == 1);
}

#[test]
fn results_come_in_order() {
    let words = ["a", "b", "c"];
    let all: Vec<Str> = thread::each(3, |i| Str::from(words[i]));

    assert!(*all[0] == *"a" && *all[2] == *"c");
    assert!(thread::each(0, |i| i).empty() && thread::count() > 0);
}

static SEEN: Atomic<u32> = Atomic::new(0);

#[test]
fn many_change_an_atomic() {
    thread::each(8, |_| for _ in 0..10000 { SEEN.add(1, Relaxed); });
    same!(SEEN.load(Relaxed), 80000);
}

#[test]
fn results_borrow_what_the_function_does() {
    let mut words = Vec::new();

    words.push("a");
    words.push("b");

    let all = thread::each(2, |i| words[i]);
    let (first, last) = thread::both(|| &words[0], || &words[1]);

    assert!(*all[1] == *"b" && **first == *"a" && **last == *"b");
}
