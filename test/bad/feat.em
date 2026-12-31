// What a scope does not allow.
#![forbid(ffi)]
#![disable(float)]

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

fn floats() {
    let x = 1.5; //! `float` is not enabled here
}

fn wide(x: f128) {} //! `f128` is not enabled here

#[enable(float)]
fn floats_good() {
    let x = 1.5;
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

struct Holder {
    x: u32,
}

#[forbid(unsafe)]
impl Holder {
    fn by_impl(&self) -> u32 {
        let p = &self.x as *const u32;

        #[unsafe(mem)] //! `mem` is forbidden here
        p.read()
    }
}

#[disable(float)]
trait Scale {
    fn scaled(&self) -> u32 {
        let x = 1.5; //! `float` is not enabled here

        x as u32
    }
}

impl Scale for Holder {}

// What a block cannot have.
fn in_a_block(p: *const u32) {
    #![unsafe(mem)] //! `unsafe` has no meaning here
    p.read();
}

fn unknown_in_a_block() {
    #![nonsense] //! there is no attribute `nonsense`
}
