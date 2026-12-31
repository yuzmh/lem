// Macros for conditions, and for code that is not there yet.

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
