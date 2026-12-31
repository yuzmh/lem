// What needs `#[unsafe]`, or no cast can do.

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

mod transmute_ptr {
    fn f(p: *const u32) -> &u32 {
        &*p //! reading through a pointer needs `#[unsafe(mem)]`
    }
}

mod safe_ptr_method {
    fn f(p: *mut u32) {
        p.write(1); //! writing through a pointer needs `#[unsafe(mem)]`
    }
}

mod int_to_ref {
    fn f() -> &u32 {
        5usize as &u32 //! a `usize` cannot become a `&u32`
    }
}

mod bool_from_int {
    fn f(x: u8) -> bool {
        x as bool //! a `u8` cannot become a `bool`
    }
}

mod enum_from_int {
    #[derive(Copy)]
    enum E {
        A,
        B,
    }

    fn f(x: u8) -> E {
        x as E //! a `u8` cannot become a `enum_from_int::E`
    }
}

mod slice_len_wrong {
    fn f(p: *const u8) -> &[u8] {
        slice_of(p, 10) //! calling `slice_of` needs `#[unsafe(mem)]`
    }
}

mod drop_call {
    fn f() {
        let mut b = new();
        b.drop(); //! values are dropped at the end of their scope
    }
}

mod trait_unsafe_call {
    trait B {
        fn b(&self, x: *const u32) -> u32;
    }

    struct Z {}
    impl B for Z {
        #[unsafe(mem)]
        fn b(&self, x: *const u32) -> u32 { //! `b` is not unsafe like this in the trait
            #[unsafe(mem)]
            *x
        }
    }

    fn m<T: B>(t: &T) -> u32 {
        t.b(0usize as *const u32) //! calling `b` needs `#[unsafe(mem)]`
    }

    fn n() {
        m(&Z {});
    }
}

mod variables {
    extern "C" {
        static environ: *const u8;
        static optind: i32 = 1; //! a static of another language has its value there
    }

    fn use_it() -> *const u8 {
        environ //! using `environ` needs `#[unsafe(ffi)]`
    }

    const AT: i32 = #[unsafe(ffi)]
    opterr; //! has no value while compiling

    extern "C" {
        static opterr: i32;
    }
}
