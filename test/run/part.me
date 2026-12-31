// Fields that are moved out of a variable, and the rest of an array.  LOG is
// what was dropped or eaten, in this order.

struct Loud {
    n: u32,
    log: *mut u64,
}

impl Loud {
    fn note(&self) {
        #[unsafe(mem)]
        {
            *self.log = *self.log * 10 + self.n as u64;
        }
    }
}

impl Drop for Loud {
    fn drop(&mut self) {
        self.note();
    }
}

struct Pair {
    a: Loud,
    b: Loud,
    n: u32,
}

struct Deep {
    p: Pair,
    q: Loud,
}

fn loud(n: u32, log: &mut u64) -> Loud {
    Loud { n, log: log as *mut u64 }
}

fn pair(n: u32, log: &mut u64) -> Pair {
    Pair { a: loud(n, log), b: loud(n + 1, log), n }
}

fn eat(l: Loud) {}

fn whole(p: Pair) {}

#[test]
fn one_field() {
    let mut log = 0u64;

    {
        let p = pair(1, &mut log);

        eat(p.b);
        assert!(p.n + p.a.n == 2);
    }

    assert!(log == 21);
}

fn maybe(c: bool, p: Pair) {
    if c {
        eat(p.b);
    }
}

#[test]
fn on_one_way() {
    let mut log = 0u64;

    maybe(true, pair(1, &mut log));
    assert!(log == 21);
    maybe(false, pair(3, &mut log));
    assert!(log == 2134);
}

#[test]
fn filled_again() {
    let mut log = 0u64;

    {
        let mut p = pair(1, &mut log);

        for i in 3..5u32 {
            eat(p.a);
            p.a = loud(i, &mut log);
        }

        whole(p);
    }

    assert!(log == 1342);
}

#[test]
fn deep() {
    let mut log = 0u64;

    {
        let d = Deep { p: pair(1, &mut log), q: loud(3, &mut log) };

        eat(d.p.b);
        eat(d.q);
    }

    assert!(log == 231);
}

#[test]
fn of_no_variable() {
    let mut log = 0u64;

    eat(pair(1, &mut log).b);
    assert!(log == 21);
}

#[test]
fn in_a_closure() {
    let mut log = 0u64;

    {
        let p = pair(1, &mut log);
        let f = || eat(p.b);

        f();
    }

    assert!(log == 21);
}

fn steps(p: Pair, c: bool) -> impl Iter<u32> {
    yield 1;

    if c {
        eat(p.b);
    }

    yield 2;
    eat(p.a);
}

#[test]
fn in_a_generator() {
    let mut log = 0u64;

    for x in steps(pair(1, &mut log), true) {
        if x == 2 {
            break;
        }
    }

    assert!(log == 21);

    for x in steps(pair(3, &mut log), false) {}

    assert!(log == 2134);
}

#[test]
fn rest_of_owners() {
    let mut log = 0u64;

    {
        let all = [loud(1, &mut log), loud(2, &mut log), loud(3, &mut log)];
        let [a, r @ ..] = all;

        assert!(a.n == 1 && r.len() == 2 && r[1].n == 3);
    }

    assert!(log == 231);
}

const fn sum(all: [u32; 5]) -> u32 {
    let [a, r @ .., b] = all;
    let mut n = 0;

    for x in &r {
        n = n * 10 + *x;
    }

    n + a + b
}

const SUM: u32 = sum([1, 2, 3, 4, 5]);

#[test]
fn rest_of_numbers() {
    let [a, b, none @ ..] = [1u32, 2];

    assert!(SUM == 240 && sum([1, 2, 3, 4, 5]) == 240);
    assert!(a + b == 3 && none.len() == 0);
}

#[test]
fn rest_of_references() {
    let mut x = 1u32;
    let mut y = 2u32;

    {
        let [a, r @ ..] = [&mut x, &mut y];

        *r[0] += *a;
    }

    assert!(y == 3);
}

#[test]
fn parts_with_their_end() {
    let a = [1, 2, 3, 4];
    let last = 3usize;

    assert!(a[1..=2] == [2, 3] && a[..=0] == [1] && a[last..=last] == [4]);
    same!((1..=5).map(|x| x * x).sum(), 55);
}

#[inline(never)]
fn upto(a: &[u8], n: usize) -> usize {
    a[..=n].len()
}

#[test(panic)]
fn an_end_behind_the_last() {
    upto(&[1, 2, 3], 3);
}

#[test(panic)]
fn an_end_that_nothing_is_behind() {
    upto(&[1, 2, 3], usize::MAX);
}
