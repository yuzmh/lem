// Large values that are built where they go, and those that must keep a place of their own.

use core::mem::{keep, swap};

#[derive(Clone, Copy, Equal, Debug)]
struct Row {
    a: [u64; 4],
    n: u64,
}

#[derive(Clone, Copy, Equal, Debug)]
struct Two {
    x: Row,
    y: Row,
}

enum Any {
    Big(Row, u8),
    Pair(Two),
    Nothing,
}

#[inline(never)]
fn row(n: u64) -> Row {
    Row { a: [n, n + 1, n + 2, n + 3], n }
}

#[inline(never)]
fn change(r: Row) -> Row {
    let mut to = r;

    to.a[0] = 99;
    to
}

#[inline(never)]
fn spoil(r: Row) -> u64 {
    let mut own = r;

    own.a = [0; 4];
    own.n += own.a[1];
    own.n
}

#[inline(never)]
fn mixed(r: &Row) -> Row {
    Row { a: [r.a[3], r.a[2], r.a[1], r.a[0]], n: r.n + 1 }
}

#[test]
fn parts_change_places() {
    let mut t = Two { x: row(1), y: row(10) };

    t = Two { x: t.y, y: t.x };
    assert!(t.x == row(10) && t.y == row(1));

    let old = t.x;

    t.x = t.y;
    t.y = old;
    assert!(t.x == row(1) && t.y == row(10));
    swap(&mut t.x, &mut t.y);
    assert!(t.x.n == 10 && t.y.n == 1);
}

#[test]
fn results_come_from_what_they_replace() {
    let mut r = row(5);

    r = mixed(&r);
    assert!(r.a[0] == 8 && r.a[3] == 5 && r.n == 6);
    r = change(r);
    assert!(r.a[0] == 99 && r.a[1] == 7);
}

#[test]
fn copies_stay_apart() {
    let a = row(3);
    let mut b = a;

    b.a[1] = 0;
    assert!(a.a[1] == 4 && b.a[1] == 0);
    assert!(spoil(a) == 3 && a == row(3));
    assert!(change(a).a[0] == 99 && a.a[0] == 3);

    let both = Two { x: a, y: a };

    b = both.x;
    b.n = 1;
    assert!(both.x.n == 3 && both.y.n == 3);
}

#[inline(never)]
fn choose(is: bool, n: u64) -> Row {
    let a = row(n);
    let mut b = row(n + 100);

    if is {
        b = a;
    } else {
        b.n = a.n;
    }

    b
}

#[test]
fn ways_meet() {
    assert!(choose(true, 1) == row(1));

    let b = choose(false, 1);

    assert!(b.a[0] == 101 && b.n == 1);
}

#[test]
fn loops_bring_old_values() {
    let mut last = row(0);
    let mut sum = 0u64;

    for i in 1..6u64 {
        let new = row(i);
        let seen = &new;

        sum += seen.a[0] * 10 + last.a[0];
        last = new;
    }

    assert!(sum == 150 + 10 && last == row(5));

    let mut x = row(1);
    let mut y = row(2);

    for _ in 0..3u32 {
        let t = x;

        x = y;
        y = t;
    }

    assert!(x == row(2) && y == row(1));
}

#[inline(never)]
fn any(k: u32) -> Any {
    let r = row(k as u64);

    match k {
        0 => Any::Nothing,
        1 => Any::Big(r, 7),
        _ => {
            let t = Two { x: r, y: change(r) };

            Any::Pair(t)
        }
    }
}

#[test]
fn variants() {
    assert!(matches!(any(0), Any::Nothing));

    match any(1) {
        Any::Big(r, k) => assert!(r == row(1) && k == 7),
        _ => panic!(),
    }

    match any(2) {
        Any::Pair(t) => assert!(t.x == row(2) && t.y.a[0] == 99),
        _ => panic!(),
    }
}

#[test]
fn addresses_stay_good() {
    let mut a = row(1);
    let at = &mut a;

    at.n = 8;

    let b = a;
    let c = keep(b);
    let seen = &c;
    let d = Two { x: *seen, y: a };

    assert!(d.x.n == 8 && d.y.n == 8 && seen.n == 8);
}

