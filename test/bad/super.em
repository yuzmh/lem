trait Named {
    fn name(&self) -> u32;
}

trait Loud: Named {}

struct Quiet;

impl Loud for Quiet {} //! no impl of the trait `Named`, which `Loud` needs
