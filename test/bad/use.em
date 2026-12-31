// What a `use` cannot name.

mod shapes {
    pub fn cube() {}

    fn hidden() {}
}

use shapes::{cube, hidden, sphere}; //! there is no `sphere`

fn main() {
    cube();
}

fn inside() {
    let x = 1u32;

    fn alone() -> u32 {
        x //! there is no `x` here
    }

    fn near() {}

    alone();
}

fn beside() {
    near(); //! there is no `near` here
}
