// Calls and types that do not fit.

struct Point {
    x: i32,
    y: i32,
}

struct Endless { //! contains itself
    a: u8,
    b: Endless,
}

trait Area {
    fn area(&self) -> u32;
}

impl Area for Point {
    fn area(&self) -> u64 { //! has other types than in the trait
        1
    }
}

fn needs_area<T: Area>(x: &T) {}

fn unknown() {
    nothing(); //! there is no `nothing` here
}

fn mixed(a: u8, b: u16) {}
fn count_args() {
    mixed(1); //! has 2 parameters, and not 1
}

fn no_impl() {
    needs_area(&1u8); //! has no impl of the trait
}

fn text() {
    let x = "a" + "b"; //! has no operator `+`
}

fn index(a: [u8; 3], i: u32) {
    a[i]; //! expected `usize`, but this is `u32`
}

fn slice_value(a: &[u8]) {
    let b = *a; //! has no known size
}

fn void_cast(p: Point) {
    p as u32; //! cannot become a `u32`
}
