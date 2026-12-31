// Statics that can change are only for unsafe code, and have no value in the compiler.

static mut N: u32 = 5;
pub static FIXED: u32 = 5;

const EARLY: u32 = #[unsafe(mem)] N; //! `N` has no value while compiling

extern "C" {
    static mut environ: usize; //! needs no `mut`
}

fn reads() -> u32 {
    N //! needs `#[unsafe(mem)]`
}

fn writes() {
    N = 1; //! needs `#[unsafe(mem)]`
}

fn borrows() -> &u32 {
    &N //! needs `#[unsafe(mem)]`
}

fn fixed() {
    FIXED = 1; //! cannot change
}

#[pure] //! `pure` may change memory of others
fn pure() {
    #[unsafe(mem)]
    N = 1;
}

#[forbid(mem)]
fn forbidden() {
    #[unsafe(mem)] //! `mem` is forbidden here
    N = 1;
}
