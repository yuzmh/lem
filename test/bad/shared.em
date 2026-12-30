// What is behind `&`, or is no `mut`, cannot change.

mod mut_from_shared {
    fn f(x: &u32) -> &mut u32 {
        &mut *x //! this cannot change, because `x` is not mutable
    }
}

mod mut_in_shared {
    struct M {
        r: &mut u32,
    }

    fn f(m: &M) {
        *m.r = 1; //! this cannot change, because `m` is not mutable
    }
}

mod mut_out_shared {
    struct M {
        r: &mut u32,
    }

    fn f(m: &M) -> &mut u32 {
        &mut *m.r //! this cannot change, because `m` is not mutable
    }
}

mod move_mut_out_shared {
    struct M {
        r: &mut u32,
    }

    fn f(m: &M) {
        let r = m.r; //! this cannot change, because `m` is not mutable
        *r = 1;
    }
}

mod static_mut_ref {
    static X: u32 = 1;
    fn f() {
        let r = &mut X; //! this cannot change, because `it` is not mutable
        *r = 2;
    }
}

mod match_mut_out {
    struct M {
        r: &mut u32,
    }

    fn f(m: &M) {
        match m.r {
            r => *r = 1, //! this cannot change, because `m` is not mutable
        }
    }
}

mod let_mut_out {
    struct M {
        r: &mut u32,
    }

    fn f(m: &M) {
        let M { r } = m;
        **r = 1; //! this cannot change, because `r` is not mutable
    }
}
