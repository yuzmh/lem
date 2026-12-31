// Values that are used in two ways at once.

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

mod two_mut_copy {
    fn f() {
        let mut x = 1u32;
        let a = &mut x;
        let b = a;
        *a = 1; //! `a` cannot change, because it is borrowed with &mut
        *b = 2;
    }
}

mod drop_order {
    struct H {
        r: &Box,
    }

    impl Drop for H {
        fn drop(&mut self) {
            let p = self.r.at;
        }
    }

    fn f() {
        let h;
        let b = new();
        h = H { r: &b };
    } //! `b` cannot change, because it is borrowed
}

mod array_refs {
    fn f() {
        let mut x = 1u32;
        let a = [&x, &x];
        x = 2; //! `x` cannot change, because it is borrowed
        let y = *a[1];
    }
}

mod tuple_refs {
    fn f() {
        let mut x = 1u32;
        let a = (&x, 1);
        x = 2; //! `x` cannot change, because it is borrowed
        let y = *a.0;
    }
}

mod opt_mut {
    fn g(x: &mut u32) -> Option<&mut u32> {
        Some(x)
    }

    fn f() {
        let mut x = 1u32;
        let a = g(&mut x);
        let b = g(&mut x); //! `x` cannot change, because it is borrowed with &mut
        match a {
            Some(r) => *r = 1,
            None => {},
        }
    }
}

mod nested_fn {
    struct S {
        a: u32,
    }

    impl S {
        fn get(&mut self) -> &mut u32 {
            &mut self.a
        }
    }

    fn f() {
        let mut s = S { a: 1 };
        let r = s.get();
        s.a = 2; //! `s.a` cannot change, because it is borrowed with &mut
        *r = 1;
    }
}

mod recursion {
    fn g(a: &u32, n: u32) -> &u32 {
        if n == 0 {
            a
        } else {
            g(a, n - 1)
        }
    }

    fn f() {
        let mut x = 1u32;
        let r = g(&x, 3);
        x = 2; //! `x` cannot change, because it is borrowed
        let y = *r;
    }
}

mod move_borrowed_arg {
    fn e(a: &Box, b: Box) {}
    fn f() {
        let b = new();
        e(&b, b); //! `b` cannot be moved, because it is borrowed
    }
}

mod assign_in_args {
    fn e(a: &u32, b: ()) {}
    fn f() {
        let mut x = 1u32;
        e(&x, {
            x = 2; //! `x` cannot change, because it is borrowed
        });
    }
}

mod index_mut_two {
    fn e(a: &mut u32, b: &mut u32) {}
    fn f() {
        let mut a = [1u32, 2];
        e(&mut a[0], &mut a[1]); //! `a` cannot change, because it is borrowed with &mut
    }
}

mod enum_overwrite {
    fn f() {
        let mut o = Some(new());
        match &o {
            Some(b) => {
                o = None; //! `o` cannot change, because it is borrowed
                let p = b.at;
            },
            None => {},
        }
    }
}

mod self_ref {
    struct S {
        a: u32,
        r: Option<&u32>,
    }

    fn f() {
        let mut s = S { a: 1, r: None };
        s.r = Some(&s.a);
        let t = s; //! `s` cannot be moved, because it is borrowed
        match t.r {
            Some(x) => assert!(*x == 1),
            None => {},
        }
    }
}

mod cond_borrow {
    fn f(c: bool) {
        let mut x = 1u32;
        let mut y = 2u32;
        let r = if c { &mut x } else { &mut y };
        y = 3; //! `y` cannot change, because it is borrowed with &mut
        *r = 1;
    }
}

mod while_let {
    fn n(x: &mut u32) -> Option<&mut u32> {
        Some(x)
    }

    fn f() {
        let mut x = 1u32;
        let mut k = &mut x;
        while let Some(r) = n(&mut *k) {
            let q = &mut *k; //! `k` cannot change, because it is borrowed with &mut
            *q = 1;
            *r = 2;
        }
    }
}

mod guard_mut {
    fn f(o: &mut Option<u32>) {
        match o {
            Some(x)
                if {
                    *x = 1;
                    true
                } =>
            {
                o_(o); //! `o` cannot change, because it is borrowed with &mut
                *x = 3;
            },
            _ => {},
        }
    }

    fn o_(o: &mut Option<u32>) {
        *o = None;
    }
}

mod read_in_call {
    struct Big {
        a: [u64; 9],
    }

    fn e(a: &mut [u64; 9], b: [u64; 9]) {}
    fn f() {
        let mut x = [1u64; 9];
        e(&mut x, x); //! `x` cannot be read, because it is borrowed with &mut
    }
}

mod glue_ref {
    struct H {
        r: &u32,
    }

    impl Drop for H {
        fn drop(&mut self) {
            assert!(*self.r == 1);
        }
    }

    fn mk(x: &u32) -> H {
        H { r: x }
    }

    fn f() {
        let mut x = 1u32;
        let h = mk(&x);
        x = 2; //! `x` cannot change, because it is borrowed
    }
}
