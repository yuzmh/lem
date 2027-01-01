use alloc::vec::Vec;

struct Part {
    x: u32,
    y: Vec<u8>,
}

struct Pair(u32, u32);

#[test]
fn together() {
    let (mut a, mut b, mut c) = (1u32, 2u32, 3u32);

    (a, b) = (b, a);
    assert!(a == 2 && b == 1);

    (a, (_, c)) = (5, ("x", 6));
    [a, b] = [a + 1, c];
    assert!(a == 6 && b == 6 && c == 6);

    let r = &mut c;

    (*r, _) = (8, 1);
    assert!(c == 8);
}

#[test]
fn parts() {
    let mut v = Vec::new();
    let mut p = Part { x: 1, y: Vec::new() };
    let mut all = [1u32, 2, 3];
    let mut a = 0;
    let mut b = 0;

    v.push(1u8);
    Part { x: a, y: p.y } = Part { x: 9, y: v };
    Pair(p.x, b) = Pair(3, 4);
    (all[0], all[2]) = (all[2], all[0]);
    assert!(a == 9 && p.y.len() == 1 && p.x == 3 && b == 4 && all == [3, 2, 1]);
}

// The first value of a name can come this way too.
#[test]
fn first() {
    let x;
    let y;
    let mut i = 0usize;
    let mut s = [0u8; 2];

    (x, y) = (1u8, true);
    (i, s[i]) = (1, x);
    assert!(y && s == [0, 1]);
}
