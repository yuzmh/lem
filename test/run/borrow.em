// Programs that look like those in `bad`, and are right.

fn set(to: &mut &u32, r: &u32) {
    *to = r;
}

#[test]
fn stored() {
    let x = 5u32;
    let y = 6u32;
    let mut r = &x;

    set(&mut r, &y);
    assert!(*r == 6);
}

struct Tree {
    value: u32,
    up: Option<&Tree>,
}

#[test]
fn trees() {
    let root = Tree { value: 1, up: None };
    let leaf = Tree {
        value: 2,
        up: Some(&root),
    };

    assert!(leaf.up.get().value + leaf.value == 3);
}

mod mut_field_ok {
    struct M {
        r: &mut u32,
    }

    fn f(m: &mut M) {
        let r = m.r;
        *r = 1;
        *m.r = 2;
    }

    pub fn g() {
        let mut x = 1u32;
        let m = M { r: &mut x };
        *m.r = 3;
        let q = m.r;
        *q = 2;
    }
}

mod swap_calls {
    struct Box {
        at: *mut u32,
    }

    impl Drop for Box {
        fn drop(&mut self) {}
    }

    fn new() -> Box {
        Box {
            at: 0usize as *mut u32,
        }
    }

    fn e(b: &mut Box, n: u32) {}
    pub fn f() {
        let mut b = new();
        let n = 1u32;
        e(&mut b, n);
        e(&mut b, n + n);
    }
}

mod poly {
    fn k<T: Copy>(a: &[T], i: usize) -> T {
        a[i]
    }

    pub fn f() {
        let a = [1u8, 2];
        let b = k(&a, 1);
    }
}

mod len_push {
    struct V {
        n: usize,
    }

    impl V {
        fn len(&self) -> usize {
            self.n
        }

        fn push(&mut self, x: usize) {
            self.n = x;
        }
    }

    pub fn f() {
        let mut v = V { n: 1 };
        v.push(v.len());
    }
}

mod nll {
    pub fn f() {
        let mut x = 1u32;
        let r = &mut x;
        *r = 2;
        x = 3;
        let s = &x;
        let t = &x;
        let u = *s + *t;
    }
}

mod fields {
    struct S {
        a: u32,
        b: u32,
    }

    fn e(a: &mut u32, b: &mut u32) {}
    pub fn f() {
        let mut s = S { a: 1, b: 2 };
        e(&mut s.a, &mut s.b);
    }
}

mod early_return {
    fn g(a: &mut [u32; 4], i: usize) -> &mut u32 {
        if a[0] == 1 {
            return &mut a[1];
        }
        a[2] = 3;
        &mut a[3]
    }
}

mod list_walk {
    enum Option<T> {
        Some(T),
        None,
    }

    struct N {
        v: u32,
        next: Option<*const N>,
    }
}

mod reassign {
    pub fn f() {
        let x = 1u32;
        let mut r = &x;
        {
            let y = 2u32;
            r = &y;
            let z = *r;
        }
        r = &x;
        let w = *r;
    }
}

mod moved_back {
    struct Box {
        at: *mut u32,
    }

    impl Drop for Box {
        fn drop(&mut self) {}
    }

    fn new() -> Box {
        Box {
            at: 0usize as *mut u32,
        }
    }

    fn e(b: Box) -> Box {
        b
    }

    pub fn f() {
        let mut b = new();
        for i in 0..3 {
            b = e(b);
        }
    }
}

#[test]
fn all() {
    nll::f();
    mut_field_ok::g();
    swap_calls::f();
    poly::f();
    reassign::f();
    moved_back::f();
}
