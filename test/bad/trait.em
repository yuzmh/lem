trait Named {
    fn name(&self) -> u32;
}

trait Loud: Named {
    fn loud(&self) -> u32 {
        self.name()
    }
}

trait Steps {
    type Item: Named;

    const N: u32;

    fn step(&self) -> Self::Item;
}

trait To<T> {
    fn to(&self) -> T;
}

struct Quiet;
struct Small;
struct Wide;

impl Steps for Small { //! no impl of the trait `Named`, as the type `Item` has to
    type Item = u8;

    const N: u32 = 1;

    fn step(&self) -> u8 {
        1
    }
}

impl Named for Wide {
    fn name(&self) -> u32 {
        1
    }
}

impl Steps for Wide {
    type Item = Wide;

    const N: u8 = 1; //! has another type than in the trait

    fn step(&self) -> Wide {
        Wide
    }
}

impl To<u8> for Small {
    fn to(&self) -> u8 {
        1
    }
}

impl To<u8> for Small { //! already has an impl
    fn to(&self) -> u8 {
        1
    }
}

impl To<u32> for Small {
    fn to(&self) -> u8 { //! has other types than in the trait
        1
    }
}

impl To<u8> for Wide {
    fn to(&self) -> u8 {
        1
    }
}

impl To<bool> for Wide {
    fn to(&self) -> bool {
        true
    }
}

fn either() {
    let x = Wide.to(); //! nothing tells which `to` of `To`
}

fn wide<T: To<u32>>(x: T) {}

fn other() {
    wide(Wide); //! has no impl of the trait `To<u32>`
}

fn numbers<T: Steps<Item = u32>>(x: T) {}

fn items() {
    numbers(Wide); //! the type `Item` of `Wide` is `Wide`, and not `u32`
}

fn missing() -> Small::Nope { //! has no type `Nope`
    1
}

fn without() -> u32 {
    Small::NOPE //! has no value `NOPE`
}

struct Boxed<T> {
    x: T,
}

impl Named for Boxed<T>
where
    T: Named,
{
    fn name(&self) -> u32 {
        self.x.name()
    }
}

fn boxed() {
    Boxed { x: 1u32 }.name(); //! `u32` has no impl of the trait `Named`
}

fn both<T>(x: T)
where
    T: Named,
    Boxed<T>: Loud,
{
}

fn neither() {
    both(Wide); //! `Boxed<Wide>` has no impl of the trait `Loud`
}

struct Circle;

impl Circle {
    const X: u32 = Self::Y; //! needs itself
    const Y: u32 = Self::X; //! needs itself
}

trait Bad: Nowhere {} //! this is not a trait

fn bare(x: &dyn To) {} //! needs 1 argument
