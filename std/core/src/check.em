// Macros that end the program, or show values, while it is written.

// The second value, which has to have the type of the first one. So `same!(x, 1)` reads the
// number as what `x` is.
#[when(os != "none")]
pub const fn alike<T>(first: &T, second: &T) -> &T {
    second
}

// Ends the program if two values differ, and shows both.
#[when(os != "none")]
pub macro same(a: Expr, b: Expr) -> Expr {
    quote {
        {
            let left = &$a;
            let right = alike(left, &$b);

            if *left != *right {
                eprintln!("same! failed, left: ", left, ", right: ", right);
                panic!();
            }
        }
    }
}

// Ends the program if two values are equal, and shows them.
#[when(os != "none")]
pub macro differ(a: Expr, b: Expr) -> Expr {
    quote {
        {
            let left = &$a;
            let right = alike(left, &$b);

            if *left == *right {
                eprintln!("differ! failed, both: ", left);
                panic!();
            }
        }
    }
}

// Shows a value and passes it on.
#[when(os != "none")]
pub macro dbg(x: Expr) -> Expr {
    quote {
        {
            let value = $x;

            eprintln!("dbg: ", value);
            value
        }
    }
}

// Stands where the code is not written yet.
pub macro todo() -> Expr {
    quote { panic!() }
}

// Whether a value fits a pattern: `matches!(x, Some(1) | None)`.
pub macro matches(x: Expr, pattern: Expr) -> Expr {
    quote {
        match $x {
            $pattern => true,
            _ => false,
        }
    }
}
