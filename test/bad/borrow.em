// References that would outlive or disturb what they point to.

struct Box {
    at: *mut u32,
}

impl Drop for Box {
    fn drop(&mut self) {}
}

struct Holder {
    r: &u32,
}

enum Option<T> {
    Some(T),
    None,
}

fn eat(b: Box) {}
fn pick(a: &u32, b: &u32) -> &u32 {
    if *a > *b {
        a
    } else {
        b
    }
}

fn second(a: &u32, b: &u32) -> &u32 {
    b
}

fn grow(v: &mut [u32; 4]) -> &mut u32 {
    &mut v[0]
}

fn two(a: &mut u32, b: &mut u32) {}
fn mixed(a: &mut u32, b: &u32) {}
fn new() -> Box {
    Box {
        at: 0usize as *mut u32,
    }
}

fn dangling() {
    let r;

    {
        let x = 5u32;

        r = &x;
    } //! `x` cannot end here

    assert!(*r == 5);
}

fn returned() -> &u32 {
    let x = 5;

    &x
} //! `x` cannot end here

fn change_lent() {
    let mut x = 1u32;
    let r = &x;

    x = 2; //! `x` cannot change, because it is borrowed

    assert!(*r == 1);
}

fn read_mut() {
    let mut x = 1u32;
    let r = &mut x;

    assert!(x == 1); //! `x` cannot be read, because it is borrowed with &mut
    *r = 2;
}

fn twice_mut() {
    let mut x = 1u32;

    two(&mut x, &mut x); //! `x` cannot change
}

fn mut_and_shared() {
    let mut x = 1u32;

    mixed(&mut x, &x); //! `x` cannot be read
}

fn move_lent() {
    let b = new();
    let r = &b;

    eat(b); //! `b` cannot be moved
    let p = r.at;
}

fn through_call() {
    let mut a = 1u32;
    let b = 2u32;
    let r = pick(&a, &b);

    a = 3; //! `a` cannot change
    assert!(*r == 2);
}

// This is fine: only `b` can be in the result.
fn through_other() {
    let mut a = 1u32;
    let b = 2u32;
    let r = second(&a, &b);

    a = 3;
    assert!(*r == 2);
}

fn element() {
    let mut v = [0u32; 4];
    let e = grow(&mut v);

    v[1] = 2; //! `v` cannot change
    *e = 1;
}

fn held() {
    let h;

    {
        let x = 1u32;

        h = Holder { r: &x };
    } //! `x` cannot end here

    assert!(*h.r == 1);
}

fn in_enum() {
    let mut x = 1u32;
    let o = Option::Some(&x);

    x = 2; //! `x` cannot change

    match o {
        Some(r) => assert!(*r == 1),
        None => {},
    }
}

fn in_loop() {
    let mut x = 0u32;
    let first = 1u32;
    let mut r = &first;

    for i in 0..3 {
        assert!(*r < 9);
        r = &x;
        x += 1; //! `x` cannot change
    }
}

// This is fine: `r` gets another value before it is read again.
fn in_loop_good() {
    let mut x = 0u32;
    let first = 1u32;
    let mut r = &first;

    for i in 0..3 {
        assert!(*r < 9);
        x += 1;
        r = &x;
    }
}

fn behind(to: &mut &u32, r: &u32) {
    *to = r;
}

fn matched() {
    let mut o = Option::Some(1u32);

    match &mut o {
        Some(x) => {
            o = Option::None; //! `o` cannot change
            *x = 2;
        },
        None => {},
    }
}

fn while_iterating() {
    let mut a = [1u32, 2, 3];

    for x in &a {
        a[0] = *x; //! `a` cannot change
    }
}

fn dropped() {
    let mut b = new();
    let r = &b;

    b = new(); //! `b` cannot change
    let p = r.at;
}
