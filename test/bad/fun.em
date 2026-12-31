// Closures, function values and objects.

fn wait() {
    let f = |x| x; //! nothing tells the types of the parameters
}

fn borrowed() {
    let mut n = 1u32;
    let f = || n += 1;

    n = 3; //! `n` cannot change
    f();
}

fn constant() {
    let n = 1u32;
    let f = || n += 1; //! `n` is not `mut`
}

struct Own {
    n: u32,
}

impl Drop for Own {
    fn drop(&mut self) {}
}

fn eat(o: Own) {}

fn twice() {
    let o = Own { n: 1 };
    let f = || eat(o);

    f();
    f(); //! `f` has no value here
}

fn escape() -> fn() -> u32 {
    let n = 1u32;

    || n //! expected `fn() -> u32`
}

fn hold<F: fn() -> u32>(f: F) -> u32 {
    f()
}

fn shape() -> u32 {
    hold(|| 1u8) //! expected `u32`, but this is `u8`
}

fn dangling() {
    let o = Own { n: 1 };
    let mut r = &o.n;
    let f;

    {
        let p = Own { n: 2 };

        f = || p.n;
        r = &p.n;
    } //! `p` cannot change, because it is borrowed
    f();
}

fn shared(f: &fn(u32)) {
    f(1u8); //! expected `u32`
}

#[no_panic] //! may end the program
fn unknown(f: fn()) {
    f();
}

trait Area {
    fn area(&self) -> u32;
    fn same(&self, other: &Self) -> bool;
}

struct Square {
    n: u32,
}

impl Area for Square {
    fn area(&self) -> u32 {
        self.n
    }

    fn same(&self, other: &Square) -> bool {
        true
    }
}

fn object(a: &dyn Area, s: &Square) {
    a.area();
    a.same(s); //! an object cannot call `same`
}

fn other(a: &u32) -> &dyn Area {
    a //! has no impl of the trait
}

fn frozen(a: &dyn Change) {
    a.change(); //! `a` is not mutable
}

trait Change {
    fn change(&mut self);
}

trait Keep {
    fn keep(&mut self, r: &u32);
}

struct Kept {
    r: &u32,
}

impl Keep for Kept {
    fn keep(&mut self, r: &u32) {
        self.r = r;
    }
}

fn keeps(k: &mut dyn Keep) {
    let n = 1u32;

    k.keep(&n);
} //! `n` cannot end here

#[unsafe(mem)]
fn raw() {}

fn taking() {
    let f = raw; //! needs `#[unsafe(mem)]`
}

mod other_results {
    trait Shape {
        fn scale(&self) -> impl fn(u32) -> fn(u32) -> u32;
    }

    struct Dot;

    fn times(x: u32) -> u32 {
        x
    }

    impl Shape for Dot {
        fn scale(&self) -> fn(u32) -> u32 { //! is no `fn(u32) -> fn(u32) -> u32`
            times
        }
    }
}
