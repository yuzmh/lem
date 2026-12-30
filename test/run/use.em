// Names of other modules, one by one and in braces.

mod shapes {
    pub mod flat {
        pub fn square() -> u32 {
            1
        }

        pub fn circle() -> u32 {
            2
        }
    }

    pub fn cube() -> u32 {
        3
    }
}

mod all {
    pub use shapes::{
        cube,
        flat::{self, circle as disk},
    };
}

use all::{
    cube, disk,
    flat::{self as plane, square},
};

#[test]
fn groups() {
    assert!(cube() == 3 && disk() == 2 && square() == 1);
}

#[test]
fn modules() {
    assert!(plane::circle() == 2 && all::flat::square() == 1);
}
