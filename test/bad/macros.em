// Macros are hygienic, and end.

macro uses_hidden() -> Expr { quote { hidden } } //! there is no `hidden` here
macro again(x: Expr) -> Expr { quote { again!($x) } } //! macros call one another too deeply
macro binds(x: Expr) -> Expr { quote { { let y = 1; $x } } }
macro number(x: Expr) -> u32 { 1 } //! a macro returns an Expr

fn sees_caller() { let hidden = 1; uses_hidden!(); }
fn endless() { again!(1); }
fn leaks() { binds!(y); } //! there is no `y` here
fn no_macro() { missing!(1); } //! there is no macro `missing`
fn no_tree() { number!(1); }
fn quotes() { quote { 1 }; } //! only a macro can quote

macro items(x: Expr) -> Items { quote { fn $x() {} } }
macro Wants(item: Item) -> Items {
    error("this type is not wanted");
}
macro names(x: Expr) -> Items { quote { struct $x; } }
macro asks(x: Expr) -> Expr { x.name(); x } //! this tree is no item

fn as_value() { items!(a); } //! `items` makes items, and no value
quotes!(1); //! there is no macro `quotes`
again!(1); //! `again` makes no items

#[derive(Wants)] //! this type is not wanted
struct Unwanted;

#[derive(Nothing)] //! there is no macro `Nothing` to derive this
struct None_;

names!(1 + 2);
fn asked() { asks!(1); }
fn too_few() { again!(); } //! `again` needs 1 argument
fn dollar() { $x; } //! `$` only is in a quotation

#[derive(Equal)]
struct Holds { inner: Plain } //! has no function `equal`
struct Plain;
