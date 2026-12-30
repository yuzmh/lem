// Each name that a module has can be found in it, so nothing brings in all.

mod shapes {
    pub fn cube() {}
}

use shapes::*; //! cannot stand here

fn main() {}
