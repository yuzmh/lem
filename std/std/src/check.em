// Checks while a program runs: macros that show values, and `expect`.

// The second value, which has to have the type of the first one. So `same!(x, 1)` reads the
// number as what `x` is.
pub const fn alike<T>(first: &T, second: &T) -> &T {
    second
}

// `x` to compare with `left`. A text needs no hint, as a `Str` compares with it.
const fn beside(x: Expr) -> Expr {
    if x.istext() {
        quote { &$x }
    } else {
        quote { alike(left, &$x) }
    }
}

// Ends the program if two values differ, and shows both.
pub macro same(a: Expr, b: Expr) -> Expr {
    let right = beside(b);

    quote {
        {
            let left = &$a;
            let right = $right;

            if *left != *right {
                eprintln!("same! failed, left: ", left, ", right: ", right);
                panic!();
            }
        }
    }
}

// Ends the program if two values are equal, and shows them.
pub macro differ(a: Expr, b: Expr) -> Expr {
    let right = beside(b);

    quote {
        {
            let left = &$a;
            let right = $right;

            if *left == *right {
                eprintln!("differ! failed, both: ", left);
                panic!();
            }
        }
    }
}

// Shows a value and passes it on.
pub macro dbg(x: Expr) -> Expr {
    quote {
        {
            let value = $x;

            eprintln!("dbg: ", value);
            value
        }
    }
}

// Values that have to be there, and what to say if they are not.
impl Option<T> {
    pub fn expect(self, why: &str) -> T {
        match self {
            Some(x) => x,
            None => {
                eprintln!(why);
                panic!()
            },
        }
    }
}

impl Result<T, E> {
    pub fn expect(self, why: &str) -> T {
        match self {
            Ok(x) => x,
            Err(e) => {
                eprintln!(why, ": ", e);
                panic!()
            },
        }
    }
}
