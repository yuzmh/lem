// Refined types and invariants that a reference could break.

mod refine_ref {
    type P = u8 where self <= 100;
    fn f() {
        let mut p: P = 5;
        let r: &mut u8 = &mut p; //! expected `&mut u8`
        *r = 200;
    }
}

mod refine_slice {
    type P = u8 where self <= 100;
    fn f() {
        let mut p: [P; 2] = [1, 2];
        let r: &mut [u8] = &mut p; //! expected `&mut [u8]`
        r[0] = 200;
    }
}

mod inv_literal_mut {
    #[inv(self.a < self.b)]
    struct S {
        a: u32,
        b: u32,
    }

    fn f() {
        let mut s = S { a: 1, b: 2 };
        let S { a, .. } = &mut s; //! `a` is part of an invariant
        *a = 9;
    }
}

mod inv_match_mut {
    #[inv(self.a < self.b)]
    struct S {
        a: u32,
        b: u32,
    }

    fn f(s: &mut S) {
        match s {
            S { a, b } => *a = 9, //! `a` is part of an invariant
        }
    }
}

mod refine_generic {
    type P = u8 where self <= 100;
    fn set<T: Copy>(p: &mut T, v: T) {
        *p = v;
    }

    fn f() {
        let mut p: P = 5;
        set::<u8>(&mut p, 200); //! expected `&mut u8`
    }
}

mod trait_pre_call {
    trait A {
        fn a(&self, x: u32) -> u32;
    }

    struct Z {}
    impl A for Z {
        #[pre(x != 0)]
        fn a(&self, x: u32) -> u32 {
            1 / x
        }
    }

    fn k<T: A>(t: &T) -> u32 {
        t.a(0) //! this call breaks a condition of the function
    }

    fn l() {
        k(&Z {});
    }
}

mod inv_deref {
    #[inv(*self.r < 5)]
    struct S {
        r: &mut u32,
    }

    fn f() {
        let mut x = 1u32;
        let s = S { r: &mut x };
        let q = s.r; //! `r` is part of an invariant
        *q = 9;
    }
}

mod inv_method {
    #[inv(self.a.v < 5)]
    struct S {
        a: V,
    }

    struct V {
        v: u32,
    }

    impl V {
        fn set(&mut self) {
            self.v = 9;
        }
    }

    fn f() {
        let mut s = S { a: V { v: 1 } };
        s.a.set(); //! `a` is part of an invariant
    }
}

mod inv_for {
    #[inv(self.a[0] < 5)]
    struct S {
        a: [u32; 2],
    }

    fn f() {
        let mut s = S { a: [1, 2] };
        for x in &mut s.a { //! `a` is part of an invariant
            *x = 9;
        }
    }
}

mod no_panic_generic {
    fn k<T>(t: &T, x: u32) -> u32 {
        1 / x //! nothing proves that a division by zero
    }

    #[no_panic]
    fn l(x: u32) {
        k(&1u8, x);
    }
}
