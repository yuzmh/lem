// Macros are hygienic, and end.

macro uses_hidden() -> Expr { quote { hidden } } //! there is no `hidden` here
macro again(x: Expr) -> Expr { quote { again!($x) } } //! macros call one another too deeply
macro binds(x: Expr) -> Expr { quote { { let y = 1; $x } } }
macro number(x: Expr) -> u32 { 1 }

fn sees_caller() { let hidden = 1; uses_hidden!(); }
fn endless() { again!(1); }
fn leaks() { binds!(y); } //! there is no `y` here
fn no_macro() { missing!(1); } //! there is no macro `missing`
fn no_tree() { number!(1); } //! a macro returns an Expr
fn quotes() { quote { 1 }; } //! only a macro can quote
