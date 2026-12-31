//! Items in functions.

fn outer(x: u32) -> u32 {
    const STEP: u32 = 3;

    #[derive(Copy, Equal)]
    struct Pair {
        a: u32,
        b: u32,
    }

    impl Pair {
        fn sum(&self) -> u32 {
            self.a + self.b + helper()
        }
    }

    enum Way {
        Up,
        Down,
    }

    let p = Pair { a: x, b: STEP };
    let w = Way::Up;

    return p.sum()
        + match w {
            Up => 1,
            Down => 2,
        };

    fn helper() -> u32 {
        100
    }
}

fn generic<T: Copy>(x: T, far: bool) -> (T, u32) {
    static ALL: [u32; 2] = [1, 2];

    fn count() -> u32 {
        ALL[1] + 5
    }

    if far {
        fn count() -> u32 {
            1
        }

        return (x, count());
    }

    (x, count())
}

#[test]
fn nested() {
    assert!(outer(4) == 108);
    assert!(generic(1u8, true).1 == 1 && generic(1u32, false).1 == 7);
}

fn two() -> u32 {
    20
}

/* The macro has a `two` of its own, and a program that uses it another one.  */
macro both() -> Expr {
    quote {
        {
            fn two() -> u32 {
                one() + 1
            }

            fn one() -> u32 {
                1
            }

            two()
        }
    }
}

#[test]
fn made() {
    fn one() -> u32 {
        10
    }

    assert!(both!() + both!() == 4 && two() + one() == 30);
}

#[test]
fn used() {
    use alloc::vec::Vec;

    fn count() -> u32 {
        fn count() -> u32 {
            1
        }

        count() + 1
    }

    let mut v = Vec::<u32>::new();

    v.push(count());
    assert!(v[0] == 2);
}
