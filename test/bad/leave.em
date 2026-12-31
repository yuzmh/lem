// Ways out of loops and functions, and native names.

enum Fault {
    Bad,
}

#[try] //! has two variants
enum Three {
    A,
    B,
    C,
}

fn three(t: Three) {
    t?;
}

fn valued() {
    while true {
        break 1; //! only `loop` has a value
    }
}

fn mixed(c: bool) {
    let x = loop {
        if c {
            break 1;
        }

        break; //! this `break` needs a value
    };
}

fn number(x: u32) {
    x?; //! `?` needs an enum with `#[try]`, and not `u32`
}

fn other(x: Option<u32>) -> Result<u32, Fault> {
    let y = x?; //! but the function returns
    Ok(y)
}

fn over(x: u32) {
    for i in x {} //! `u32` cannot be the values of a loop
}

fn steps() -> gen<u32> {
    yield; //! a `u32` is expected behind `yield`
}

struct Held {}

impl Drop for Held {
    fn drop(&mut self) {}
}

fn ends(mut h: Held) {
    h.drop(); //! values are dropped at the end of their scope
}

struct Plain {}

impl Plain {
    fn make() {}
}

fn method(p: Plain) {
    p.make(); //! `make` has no parameter `self`
}

fn native() {
    core::nothing(1); //! there is no `nothing` in core
}

fn atoms() {
    let x = atomic::new(1u32, 2u32); //! `atomic::new` has one parameter
}
