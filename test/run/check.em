// Refined types, conditions, and what is proven of them.

type Percent = u8 where self <= 100;

#[inline(never)]
fn some(n: u8) -> u8 {
    n
}

#[test]
fn refined() {
    let p: Percent = 40;
    let q = p + 10;

    assert!(q == 50);
}

#[test(panic)]
fn unrefined() {
    let p: Percent = some(101);
}

#[pre(b != 0)]
#[post(result <= a)]
fn div(a: u32, b: u32) -> u32 {
    a / b
}

#[no_panic]
fn safe(a: u32) -> u32 {
    let n = div(a, 4);

    a - n
}

#[test(panic)]
fn broken() {
    div(1, some(0) as u32);
}

#[test]
fn contracts() {
    assert!(safe(100) == 75);
}

// What is known of `r` in one branch does not hold in the other.
fn branches(a: usize, b: usize) -> u8 {
    let t = [1u8; 10];
    let r = a / b;

    if a < 10 {
        t[r]
    } else {
        t[r]
    }
}

#[test]
fn inside() {
    assert!(branches(9, 1) == 1);
    assert!(branches(90, 10) == 1);
}

#[test(panic)]
fn otherbranch() {
    branches(100, 1);
}
