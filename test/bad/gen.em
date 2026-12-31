// What generators cannot do.

fn itself(n: u32) -> impl Iter<u32> { //! contain itself
    yield n;
    yield each itself(n - 1);
}

fn inside() -> impl Iter<u32> {
    let a = [1u32, 2];
    let r = &a; //! which can move at a `yield`

    yield 1;
    yield r[0];
}

fn gives() -> impl Iter<&u32> {
    let a = 5u32;

    yield &a; //! which can move at a `yield`
}

fn twice(a: &mut u32) -> impl Iter<&mut u32> {
    loop {
        yield a; //! because it is borrowed with &mut
    }
}

fn count(n: u32) -> impl Iter<u32> {
    for i in 0..n {
        yield i;
    }
}

fn outlives() -> impl Iter<u32> {
    let a = 1u32;

    yield a;
    yield true; //! expected `u32`
}

fn above(a: &[u32]) -> impl Iter<u32> {
    for x in a {
        yield *x;
    }
}

fn changed() {
    let mut a = [1u32, 2];
    let mut g = above(&a);

    a[0] = 5; //! because it is borrowed
    g.next();
}

fn fixed() {
    let g = count(1);

    g.next(); //! is not `mut`
}

fn plain() {
    yield 1; //! only a function that returns `impl Iter<T>` can yield
}

fn copied() {
    let g = count(1);
    let h = g;
    let i = g; //! has no value here
}

fn stored(g: &Iter<u32>) {} //! `Iter` is not a type
