pub type Half = u16;

pub trait Twice {
    fn twice(&self) -> Self;
}

pub trait None {
    fn none(&self) -> bool;
}

impl Twice for float {
    fn twice(&self) -> Self {
        *self * 2.0
    }
}

impl None for int {
    fn none(&self) -> bool {
        *self == 0
    }
}
