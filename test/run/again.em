// Functions that call themselves borrow what they return, and no more.

struct Keeper {
    r: &u32,
}

// It never returns `b`, and says so to its callers.
fn last(a: &u32, b: &u32, n: u32) -> &u32 {
    if n == 0 {
        a
    } else {
        last(a, b, n - 1)
    }
}

// The first gives `a` back, though only the second returns it.
fn even(a: &u32, b: &u32, n: u32) -> &u32 {
    if n == 0 {
        b
    } else {
        odd(a, b, n - 1)
    }
}

fn odd(a: &u32, b: &u32, n: u32) -> &u32 {
    if n == 0 {
        a
    } else {
        even(b, b, n - 1)
    }
}

// Here each turn changes places.
fn turning(a: &u32, b: &u32, n: u32) -> &u32 {
    if n == 0 {
        a
    } else {
        turning(b, a, n - 1)
    }
}

fn keep(k: &mut Keeper, r: &u32, other: &u32, n: u32) {
    if n == 0 {
        k.r = r;
    } else {
        keep(k, r, other, n - 1);
    }
}

#[test]
fn what_calls_itself_borrows_no_more_than_it_returns() {
    let a = 1u32;
    let mut b = 2u32;
    let r = last(&a, &b, 3);

    b = 5;
    assert!(*r == 1 && b == 5);

    let mut k = Keeper { r: &a };

    keep(&mut k, &a, &b, 2);
    b = 6;
    assert!(*k.r == 1 && b == 6);
}
