// Generators and tasks.

fn count(from: u32, to: u32) -> impl Iter<u32> {
    for i in from..to {
        yield i;
    }
}

fn evens() -> impl Iter<u64> {
    let mut n = 0u64;
    loop {
        yield n;
        n += 2;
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
    let mut i = 0;

    loop {
        if i == limit {
            return;
        }

        yield i;
        i += 1;
    }
}

#[test]
fn values() {
    let mut sum = 0;

    for x in count(0, 5) {
        sum += x;
    }
    for x in both() {
        sum += x;
    }
    for x in upto(4) {
        sum += x;
    }

    assert!(sum == 10 + 114 + 6);

    let mut g = evens();

    g.next();
    assert!(g.next() == Some(2) && g.next() == Some(4));

    let mut h = count(0, 1);

    assert!(h.next() == Some(0) && h.next() == None && h.next() == None);
}

#[test]
fn borrowed() {
    let a = [4u32, 9, 2, 7];
    let mut n = 0;

    for x in above(&a, 3) {
        n = n * 10 + *x;
    }

    assert!(n == 497);
}

// Counts how many are dropped.
struct Mark {
    to: *mut u32,
    by: u32,
}

impl Drop for Mark {
    fn drop(&mut self) {
        #[unsafe(mem)]
        {
            *self.to = *self.to + self.by;
        }
    }
}

fn marks(to: *mut u32, first: Mark) -> impl Iter<Mark> {
    let second = Mark { to, by: 10 };

    yield Mark { to, by: 100 };
    yield second;

    let third = Mark { to, by: 1000 };

    yield Mark { to, by: 100 };
}

fn run(steps: u32) -> u32 {
    let mut n = 0u32;
    let to = &mut n as *mut u32;

    {
        let mut g = marks(to, Mark { to, by: 1 });

        for _ in 0..steps {
            g.next();
        }
    }

    n
}

#[test]
fn dropped() {
    assert!(run(0) == 1 && run(1) == 111 && run(2) == 111);
    assert!(run(3) == 1211 && run(4) == 1211 && run(9) == 1211);
}

fn doubled<G: Iter<u32>>(from: G) -> impl Iter<u32> {
    let mut g = from;

    while let Some(x) = g.next() {
        yield 2 * x;
    }
}

fn pairs<T: Clone>(a: T, n: usize) -> impl Iter<(usize, T)> {
    for i in 0..n {
        yield (i, a.clone());
    }
}

fn parts(limits: [u32; 3]) -> impl Iter<u32> {
    let mut all = limits;

    for i in 0..3 {
        while all[i] > 0 {
            all[i] -= 1;
            yield all[i] + 10 * i as u32;
        }
    }
}

#[test]
fn generic() {
    let mut sum = 0;

    for x in doubled(doubled(count(0, 4))) {
        sum += x;
    }

    assert!(sum == 24);

    for (i, x) in pairs(Some(5u32), 3) {
        sum += i as u32 + x.or(0);
    }

    assert!(sum == 42);

    let mut n = 0;

    for x in parts([1, 0, 2]) {
        n = n * 100 + x;
    }

    assert!(n == 2120);
}

const fn total(n: u32) -> u32 {
    let mut sum = 0;
    for x in count(0, n) {
        sum += x;
    }
    sum
}

const TOTAL: u32 = total(5);

#[test]
fn compiled() {
    assert!(TOTAL == 10);
}

fn waits(n: u32, to: *mut u32) -> impl Iter<()> {
    for i in 0..n {
        yield;
    }

    #[unsafe(mem)]
    {
        *to = *to + n;
    }
}

#[test]
fn tasks() {
    let mut done = 0u32;
    let to = &mut done as *mut u32;
    let mut a = waits(3, to);
    let mut b = waits(5, to);
    let mut turns = 0;

    while a.next().some() | b.next().some() {
        turns += 1;
    }

    assert!(done == 8 && turns == 5);
}

fn once(p: &mut u32) -> impl Iter<&mut u32> {
    yield p;
}

struct Pair { a: u32, b: u32 }

impl Pair {
    fn both(&mut self) -> impl Iter<&mut u32> {
        yield &mut self.a;
        yield &mut self.b;
    }
}

#[test]
fn changes() {
    let mut p = Pair { a: 1, b: 2 };

    for x in p.both() {
        *x += 10;
    }

    for x in once(&mut p.a) {
        *x *= 2;
    }

    assert!(p.a == 22 && p.b == 12);
}
