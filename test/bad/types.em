// Types that do not fit.

struct Point { x: i32, y: i32 }

fn assign() { let x: u8 = 1u16; } //! expected `u8`, but this is `u16`
fn literal() { let x: u8 = 256; } //! this number is not a `u8`
fn late() { let x = 300; let y: u8 = x; } //! this number is not a `u8`
fn negative() { let x: u8 = -1; } //! this number is not a `u8`
fn mixed(a: u8, b: u16) { a + b; } //! the operands of `+` are `u8` and `u16`
fn condition() { if 1 {} } //! expected `bool`
fn branches(c: bool) { let x = if c { 1u8 } else { 2u16 }; } //! expected `u8`
fn result() -> u32 {} //! expected `u32`, but this is `()`
fn field(p: Point) { p.z; } //! has no field `z`
fn missing() { Point { x: 1 }; } //! there are 2 values, and not 1
fn twice() { Point { x: 1, x: 2 }; } //! is here twice
