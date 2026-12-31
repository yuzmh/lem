use std::rand::{self, Rand};

#[test]
fn a_seed_gives_the_same_again() {
    let (mut a, mut b) = (Rand::from(1), Rand::from(1));

    for _ in 0..100 {
        same!(a.next(), b.next());
    }

    assert!(Rand::from(2).next() != Rand::from(3).next());
}

#[test]
fn ranges_stay_inside_and_reach_all() {
    let mut r = Rand::from(5);
    let mut seen = [false; 6];

    for _ in 0..1000 {
        let n = r.range(-3i32, 3);

        assert!(n >= -3 && n < 3);
        seen[(n + 3) as usize] = true;
    }

    assert!(seen == [true; 6]);
    same!(r.range(u64::MAX - 1, u64::MAX), u64::MAX - 1);
    assert!(r.range(i64::MIN, i64::MAX) < i64::MAX);
    assert!(r.range(10u8, 12) < 12);
}

#[test]
fn picking() {
    let mut r = Rand::from(5);
    let all = ['a', 'b', 'c'];
    let mut seen = [false; 3];

    for _ in 0..100 {
        seen[(*r.pick(&all).get() - 'a') as usize] = true;
    }

    assert!(seen == [true; 3]);
    assert!(r.pick::<u8>(&[]).none());
}

#[test]
fn secrets_differ() {
    let mut a = [0u8; 600];
    let mut b = [0u8; 600];

    assert!(rand::secret(&mut a).ok() && rand::secret(&mut b).ok());
    assert!(a != b && a[..300] != a[300..]);
    assert!(rand::secret(&mut []).ok());
    assert!(Rand::new().next() != Rand::new().next());
}

#[test]
fn numbers_are_spread() {
    let mut a = Rand::from(1);
    let mut b = Rand::from(1);
    let mut seen = [0u32; 6];

    for i in 0..6000 {
        let n = a.below(6);

        same!(n, b.below(6));
        seen[n as usize] += 1;

        let x = a.float();

        assert!(x >= 0.0 && x < 1.0 && x == b.float());
    }

    for n in &seen {
        assert!(*n > 800 && *n < 1200);
    }

    let mut all = [1, 2, 3, 4, 5, 6, 7, 8];

    a.shuffle(&mut all);
    all.sort();
    same!(all, [1, 2, 3, 4, 5, 6, 7, 8]);
}
