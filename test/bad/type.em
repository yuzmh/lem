// Types that do not fit.

struct Point {
    x: i32,
    y: i32,
}

fn assign() {
    let x: u8 = 1u16; //! expected `u8`, but this is `u16`
}

fn literal() {
    let x: u8 = 256; //! this number is not a `u8`
}

fn late() {
    let x = 300; //! this number is not a `u8`
    let y: u8 = x;
}

fn negative() {
    let x: u8 = -1; //! this number is not a `u8`
}

fn mixed(a: u8, b: u16) {
    a + b; //! the operands of `+` are `u8` and `u16`
}

fn condition() {
    if 1 {} //! expected `bool`
}

fn branches(c: bool) {
    let x = if c { 1u8 } else { 2u16 }; //! expected `u8`
}

fn result() -> u32 {} //! expected `u32`, but this is `()`

fn dropped(x: u32) -> u32 {
    x + x; //! expected `u32`, but the `;` behind this drops it
}

fn dropped_inside(x: u32) -> u32 {
    if x > 1 {
        x; //! but the `;` behind this drops it
    } else {
        2
    }
}
fn field(p: Point) {
    p.z; //! has no field `z`
}

fn missing() {
    Point { x: 1 }; //! there are 2 values, and not 1
}

fn twice() {
    Point { x: 1, x: 2 }; //! is here twice
}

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

mod copy_struct_mut {
    #[derive(Copy)]
    struct M { //! `copy_struct_mut::M` cannot be Copy
        r: &mut u32,
    }
}

mod copy_struct_drop {
    #[derive(Copy)]
    struct M { //! `copy_struct_drop::M` cannot be Copy
        r: Box,
    }
}

mod const_oob {
    const A: [u8; 2] = [1, 2];
    const B: u8 = A[2]; //! this index is out of bounds
    fn f() -> u8 {
        B
    }
}

mod huge_array {
    fn f() {
        let a = [0u8; 18446744073709551615]; //! `[u8; 18446744073709551615]` has more than 2 GB
    }
}

mod generic_body {
    fn k<T>(t: &T) -> u8 {
        200u8 + 100 //! this overflows
    }

    fn l() {
        k(&1u8);
    }
}
