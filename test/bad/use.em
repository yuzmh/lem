// What a `use` cannot name.

mod shapes {
    pub fn cube() {}

    fn hidden() {}
}

use shapes::{
    cube,
    hidden, //! is private
    sphere, //! there is no `sphere`
};

fn main() {
    cube();
}
