// References that live longer than what they lead to.

mod ret_param {
    fn g(x: u32) -> &u32 {
        &x //! `x` cannot end here, because it is borrowed
    }
}

mod ret_slice {
    fn g() -> &[u32] {
        let a = [1u32, 2];
        &a
    } //! `a` cannot end here, because it is borrowed
}

mod ret_struct {
    struct H {
        r: &u32,
    }

    fn g() -> H {
        let x = 1u32;
        H { r: &x }
    } //! `x` cannot end here, because it is borrowed
}

mod push_through {
    struct L {
        r: &u32,
    }

    fn set(l: &mut L, x: &u32) {
        l.r = x;
    }

    fn f() {
        let y = 1u32;
        let mut l = L { r: &y };
        {
            let x = 2u32;
            set(&mut l, &x);
        } //! `x` cannot end here, because it is borrowed
        let z = *l.r;
    }
}

mod replace_loop {
    fn f() {
        let y = 1u32;
        let mut r = &y;
        for i in 0..2 {
            let x = i as u32;
            r = &x;
        } //! `x` cannot end here
        let z = *r;
    }
}
