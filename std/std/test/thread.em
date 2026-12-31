use alloc::{Str, Vec};
use std::{sync::{Channel, Lock, Once}, thread};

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

#[test]
fn one_at_a_time() {
    let total = Lock::new(0u64);

    thread::each(16, |_| for _ in 0..10000 { *total.lock() += 1; });
    same!(*total.lock(), 160000);
}

#[test]
fn a_turn_ends_with_the_guard() {
    let all = Lock::new(Vec::new());

    {
        let mut turn = all.lock();

        turn.push(1);
        assert!(all.try_lock().none());
    }

    assert!(all.try_lock().some());
    same!(all.lock().len(), 1);
}

#[test]
fn threads_wait_for_one_that_takes_long() {
    let n = Lock::new(0);

    thread::both(
        || {
            let mut turn = n.lock();

            std::time::sleep(20 * std::time::MS);
            *turn += 1;
        },
        || thread::each(4, |_| *n.lock() += 1),
    );

    same!(*n.lock(), 5);
}

static MADE: Atomic<u32> = Atomic::new(0);
static NAME: Once<Str> = Once::new();

#[test]
fn made_once() {
    let all = thread::each(16, |_| NAME.get(|| {
        MADE.add(1, Relaxed);
        std::time::sleep(std::time::MS);
        Str::from("lemon")
    }).len());

    assert!(all.iter().all(|n| *n == 5));
    same!(MADE.load(Relaxed), 1);
}

#[test]
fn every_value_arrives_once() {
    let jobs = Channel::new();
    let done = Channel::new();

    thread::both(
        || {
            thread::each(8, |_| while let Some(n) = jobs.recv() {
                done.send(n);
            });
            done.close();
        },
        || {
            for n in 0..10000u64 {
                assert!(jobs.send(n));
            }

            jobs.close();
        },
    );

    let (mut total, mut count) = (0u64, 0);

    while let Some(n) = done.recv() {
        total += n;
        count += 1;
    }

    assert!(total == 49995000 && count == 10000);
}

#[test]
fn one_sender_keeps_its_order() {
    let c = Channel::new();

    thread::both(
        || for n in 0..1000u32 {
            c.send(n);

            if n % 100 == 0 {
                std::time::sleep(std::time::MS);
            }
        },
        || for want in 0..1000 {
            same!(c.recv().get(), want);
        },
    );
}

#[test]
fn a_closed_channel() {
    let c = Channel::new();

    assert!(c.send(Str::from("a")));
    c.close();
    assert!(!c.send(Str::from("b")));
    same!(&*c.recv().get(), "a");
    assert!(c.recv().none() && c.recv().none());
}
