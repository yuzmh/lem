// What a scope does not allow.
#![forbid(ffi)]
#![disable(range)]

extern "C" {
    fn getpid() -> i32;
}

fn pid() {
    #[unsafe(ffi)] //! `ffi` is forbidden here
    getpid();
}

fn bare() {
    getpid(); //! needs `#[unsafe(ffi)]`
}

fn read(p: *const u8) {
    *p; //! needs `#[unsafe(mem)]`
}

fn read_good(p: *const u8) {
    #[unsafe(mem)]
    *p;
}

fn loops() {
    for i in 0..3 {} //! `range` is not enabled here
}

fn wide(x: f128) {} //! `f128` is not enabled here

#[enable(range)]
fn loops_good() {
    for i in 0..3 {}
}

#[enable(ffi)] //! `ffi` is forbidden by a scope around this
fn sneaky() {}

#[unsafe(mem)]
fn trusted(p: *const u8) -> u8 {
    #[unsafe(mem)]
    *p
}

fn calls(p: *const u8) {
    trusted(p); //! needs `#[unsafe(mem)]`
}

#[unsafe(mem)]
fn own_body(p: *const u8) -> u8 {
    *p //! needs `#[unsafe(mem)]`
}

macro peek(p: Expr) -> Expr {
    quote { #[unsafe(ffi)] getpid() } //! `ffi` is forbidden here
}

fn by_macro() {
    peek!(1);
}

fn nested() {
    #![forbid(mem)]

    #[unsafe(mem)] //! `mem` is forbidden here
    {}
}

fn same<T>(x: T) -> T {
    x
}

#[forbid(float)]
fn by_generic() {
    same(1.5); //! `float` is forbidden here
}

#[typo] //! there is no attribute `typo`
fn attribute() {}
