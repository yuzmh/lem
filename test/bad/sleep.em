// A generator that nobody calls, behind an error in another one.

fn count(from: u32, to: u32) -> impl Iter<u32> {
    for i in from..to {
        yield i;
    }
}
fn evens() -> impl Iter<u64> {
    let mut n = 0u64;
    loop {
        yield n;
    }
}
fn both() -> impl Iter<u32> {
    yield each count(1, 3);
    yield 100;
    yield each count(5, 7);
}
fn above(a: &[u32], limit: u32) -> impl Iter<&u32> {
    for x in a {
        if *x > limit {
            yield x;
        }
    }
}
fn upto(limit: u32) -> impl Iter<u32> {
    loop {
        if i == limit { //! there is no `i` here
        }
    }
}
fn values() {
    let mut sum = 0;
    for x in count(0, 5) {
    }
    for x in both() {
    }
    let mut h = count(0, 1);
}
fn borrowed() {
}
struct Mark {
}
impl Drop for Mark {
    fn drop(&mut self) {
        {
        }
    }
}
fn marks(to: *mut u32, first: Mark) -> impl Iter<Mark> {
    yield first;
}