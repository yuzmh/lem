// Mistakes in functions that nobody uses.
trait Size {
    fn size(&self) -> u32;
}

fn once1<T: Size>(x: &T) -> u32 {
    x.sise() //! no type has a function `sise`
}

fn once2<T>(x: T) -> T {
    nothing //! there is no `nothing` here
}

fn once3<T>(x: T) {
    let y: Missing = 1; //! there is no type `Missing`
}

fn once4<T>(x: T) {
    two(1); //! `two` has 2 parameters, and not 1
}

fn once5<T>(x: T) {
    for i in 0..3 {}
    i; //! there is no `i` here
}

fn once6<T>(x: T) -> Option<T> {
    Some(x, x) //! `Some` has 1 value, and not 2
}

fn once7<T>(x: Pair2<T>) -> T {
    let Pair2 { a, c } = x; //! `Pair2` has no field `c`
    a
}

fn once8<T>(x: &Pair2<T>) -> bool {
    x.b.z == 1 //! has no field `z`
}

fn once9<T>(x: T) {
    unknown!(x); //! there is no macro `unknown`
}

fn two(a: u32, b: u32) -> u32 {
    a + b
}

struct Inner {
    y: u32,
}

struct Pair2<T> {
    a: T,
    b: Inner,
}

impl Pair2<T> {
    fn get(&self) -> u32 {
        self.b.y + self.d //! `Pair2` has no field `d`
    }
}

trait Later {
    fn one(&self) -> u32;
    fn both(&self) -> u32 {
        self.one() + three //! there is no `three` here
    }
}
