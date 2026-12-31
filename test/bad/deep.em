// Who moves or borrows a value with a `&mut` could change what that points to, so nothing can be
// borrowed through it then.

use alloc::{vec, Vec};

struct Holder { v: &mut Vec<u32> }

struct Number { r: &mut u32 }

fn grow(v: &mut Vec<u32>) {
    for i in 0..1000 {
        v.push(i);
    }
}

fn moved() {
    let mut v = vec!(42u32);
    let h = Holder { v: &mut v };
    let s = &h.v[0];
    let k = h; //! `h` cannot be moved, because it is borrowed

    grow(k.v);
    println!(*s);
}

fn swapped() {
    let mut x = vec!(42u32);
    let mut y = vec!(7u32);
    let mut a = &mut x;
    let mut b = &mut y;
    let s = &a[0];

    core::swap(&mut a, &mut b); //! `a` cannot change, because it is borrowed
    grow(b);
    println!(*s);
}

fn shared() {
    let mut x = 1u32;
    let h = Number { r: &mut x };
    let s = &mut *h.r;
    let t = &h; //! `h` cannot be read, because it is borrowed with &mut

    *s = 5;
    println!(*t.r);
}

fn taken() {
    let mut x = 1u32;
    let h = (&mut x, 2);
    let s = &mut *h.0;
    let (k, _) = h; //! because it is borrowed with &mut

    *k = 7;
    *s = 6;
}

fn captured() {
    let mut x = 1u32;
    let h = (&mut x, 2);
    let s = &mut *h.0;
    let f = |n: u32| { *h.0 = n; }; //! because it is borrowed with &mut

    f(3);
    *s = 6;
    f(4);
}

// The old target of a reference that gets a new one has no other name, and what is behind a shared
// reference does not care who else has it.
fn fine() {
    let mut x = 1u32;
    let mut y = 2u32;
    let mut r = &mut x;
    let s = &mut *r;

    r = &mut y;
    *r = 5;
    *s = 3;

    let all = (&y, 1);
    let one = &*all.0;
    let both = all;

    println!(*one, *both.0);
}
