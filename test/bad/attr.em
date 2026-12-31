// Attributes where they have no meaning.

#[inline] //! `inline` has no meaning here
struct A {}

#[nothing] //! there is no attribute `nothing`
fn b() {}

#[cold(1)] //! `cold` has no arguments
fn c() {}

#[inline(often)] //! write `always` or `never`
fn often() {}

#[inline(always, never)] //! `inline` needs other arguments
fn both() {}

#[align(3)] //! a power of two up to 4096
struct D {
    n: u8,
}

fn e(n: u32) {
    #[unroll(2)] //! `unroll` has no meaning here
    if n == 1 {}
}

#[packed]
struct F {
    a: u8,
    b: u32,
}

fn g(f: &F) -> &u32 {
    &f.b //! may have any address
}

#[target(avx2)]
fn h() {}

fn i() {
    h(); //! calling `h` needs `#[unsafe(asm)]`
}

#[deny(unused)]
fn j() {
    let n = 1; //! the variable `n` is never used
}

#[repr(u8)]
enum K {
    One = 300, //! does not fit
}

#[repr(rust)] //! `repr` has `c`
enum L {
    One,
}

#[repr(align(8))] //! a struct has `repr(c)`
struct Aligned {
    x: u8,
}

mod twice {
    #[inline]
    #[inline(never)] //! there already is a `inline`
    fn f() {}
}

mod selves {
    fn f(self: u32) -> u32 { //! only functions in an `impl` or a trait have `self`
        self
    }
}

mod promised {
    trait Sum {
        #[pure]
        fn sum(&self) -> u32;
    }

    struct A {
        x: *mut u32,
    }

    impl Sum for A {
        fn sum(&self) -> u32 { //! may change memory of others
            #[unsafe(mem)]
            {
                *self.x = 1;
            }

            1
        }
    }
}

mod instructions {
    #[target(avx512f)]
    fn wide() {}

    #[target(avx2)]
    fn other() {
        wide(); //! calling `wide` needs `#[unsafe(asm)]`
    }

    fn address() -> fn() {
        wide //! taking `wide` needs `#[unsafe(asm)]`
    }

    trait Go {
        fn go(&self);
    }

    impl Go for u32 {
        #[target(avx2)]
        fn go(&self) {} //! `go` is not unsafe like this in the trait
    }
}
