// Moves, drops and borrows, with memory from C.

extern "C" {
    fn malloc(size: usize) -> *mut u8;
    fn free(at: *mut u8);
}

#[try]
enum Option<T> {
    Some(T),
    None,
}

impl Option<T> {
    fn unwrap(self) -> T {
        match self {
            Some(x) => x,
            None => panic!(),
        }
    }

    fn is_some(&self) -> bool {
        match self {
            Some(_) => true,
            None => false,
        }
    }
}

// Adds its number to a sum in memory when it is dropped.
struct Tick {
    to: *mut u32,
    by: u32,
}

impl Drop for Tick {
    fn drop(&mut self) {
        #[unsafe(mem)]
        {
            *self.to = *self.to *% 10 +% self.by;
        }
    }
}

fn tick(to: &mut u32, by: u32) -> Tick {
    Tick {
        to: to as *mut u32,
        by,
    }
}

fn eat(t: Tick) {}

fn give(t: Tick) -> Tick {
    t
}

struct Two {
    a: Tick,
    b: Tick,
}

// A list that grows, as a library would write it.
#[inv(self.len <= self.cap)]
struct Vec<T> {
    at: *mut T,
    len: usize,
    cap: usize,
}

impl Vec<T> {
    fn new() -> Self {
        Self {
            at: 0usize as *mut T,
            len: 0,
            cap: 0,
        }
    }

    fn push(&mut self, x: T) {
        if self.len == self.cap {
            let cap = if self.cap == 0 { 4 } else { self.cap * 2 };
            let at = #[unsafe(ffi)]
            malloc(cap * __size::<T>()) as *mut T;

            for i in 0..self.len {
                #[unsafe(mem)]
                at.at(i).write(self.at.at(i).read());
            }

            #[unsafe(ffi)]
            free(self.at as *mut u8);
            self.cap = cap;
            self.at = at;
        }

        #[unsafe(mem)]
        self.at.at(self.len).write(x);
        self.len += 1;
    }

    fn pop(&mut self) -> Option<T> {
        if self.len == 0 {
            return None;
        }

        self.len -= 1;
        Some(
            #[unsafe(mem)]
            self.at.at(self.len).read(),
        )
    }

    fn all(&self) -> &[T] {
        #[unsafe(mem)]
        __slice(self.at as *const T, self.len)
    }

    fn get(&mut self, i: usize) -> &mut T {
        assert!(i < self.len);
        #[unsafe(mem)]
        &mut *self.at.at(i)
    }
}

impl Drop for Vec<T> {
    fn drop(&mut self) {
        while let Some(x) = self.pop() {}

        #[unsafe(ffi)]
        free(self.at as *mut u8);
    }
}

#[test]
fn order() {
    let mut n = 0;

    {
        let a = tick(&mut n, 1);
        let b = tick(&mut n, 2);
    }

    assert!(n == 21);
}

#[test]
fn moved() {
    let mut n = 0;

    {
        let a = tick(&mut n, 1);
        let b = tick(&mut n, 2);

        eat(a);
        eat(tick(&mut n, 3));
    }

    assert!(n == 132);
}

#[test]
fn sometimes() {
    let mut n = 0;

    for i in 0..3 {
        let a = tick(&mut n, i + 1);

        if i == 1 {
            eat(give(a));
        }
    }

    assert!(n == 123);
}

#[test]
fn replaced() {
    let mut n = 0;

    {
        let mut a = tick(&mut n, 1);

        a = tick(&mut n, 2);
        a = give(a);
    }

    assert!(n == 12);
}

#[test]
fn apart() {
    let mut n = 0;

    {
        let two = Two {
            a: tick(&mut n, 1),
            b: tick(&mut n, 2),
        };
        let Two { a, .. } = two;

        assert!(n == 2);
    }

    assert!(n == 21);
}

#[test]
fn early() {
    let mut n = 0;

    leave_early(&mut n, true);
    assert!(n == 1);
    n = 0;
    leave_early(&mut n, false);
    assert!(n == 21);
}

fn leave_early(n: &mut u32, now: bool) {
    let a = tick(n, 1);

    if now {
        return;
    }

    let b = tick(n, 2);
}

#[test]
fn lists() {
    let mut n = 0;

    {
        let mut v: Vec<Tick> = Vec::new();

        for i in 1..=6 {
            v.push(tick(&mut n, i));
        }

        eat(v.pop().unwrap());
        assert!(v.all().len() == 5);
        assert!(v.all()[2].by == 3);
        v.get(0).by = 9;
    }

    assert!(n == 654329);
}

#[test]
fn many() {
    let mut v: Vec<u64> = Vec::new();

    for i in 0u64..1000 {
        v.push(i * i);
    }

    let mut sum = 0;

    for x in v.all() {
        sum += *x;
    }

    assert!(sum == 332833500);
    v.push(v.len as u64);
    assert!(v.pop().unwrap() == 1000);
}

fn first(a: &[u32], b: &[u32]) -> &[u32] {
    if a.len() > b.len() {
        a
    } else {
        b
    }
}

fn head(v: &mut Vec<u32>) -> &mut u32 {
    v.get(0)
}

#[test]
fn lent() {
    let a = [1u32, 2, 3];
    let r;

    {
        let b = [4u32, 5];

        r = first(&a, &a);
        assert!(first(&b, &a).len() == 3);
    }

    assert!(r[2] == 3);

    let mut v: Vec<u32> = Vec::new();

    v.push(1);
    *head(&mut v) += 41;
    assert!(v.all()[0] == 42);
}

fn half(n: u32) -> Option<u32> {
    if n % 2 == 0 {
        Some(n / 2)
    } else {
        None
    }
}

fn quarter(n: u32) -> Option<u32> {
    Some(half(half(n)?)?)
}

#[test]
fn trying() {
    assert!(quarter(12).unwrap() == 3);
    assert!(!quarter(6).is_some());
}

fn ticking(n: &mut u32, good: bool) -> Option<Tick> {
    if good {
        Some(tick(n, 7))
    } else {
        None
    }
}

fn both(n: &mut u32, good: bool) -> Option<u32> {
    let a = ticking(n, true)?;
    let b = ticking(n, good)?;

    Some(a.by + b.by)
}

#[test]
fn tryingdrops() {
    let mut n = 0;

    assert!(both(&mut n, true).unwrap() == 14);
    assert!(n == 77);
    n = 0;
    assert!(!both(&mut n, false).is_some());
    assert!(n == 7);
}

struct Count {
    n: u32,
}

impl Iter<u32> for Count {
    fn next(&mut self) -> core::Option<u32> {
        if self.n == 5 {
            return core::Option::None;
        }

        self.n += 1;
        core::Option::Some(self.n)
    }
}

#[test]
fn iterating() {
    let mut sum = 0;

    for x in (Count { n: 0 }) {
        sum += x;
    }

    assert!(sum == 15);
}

#[test(panic)]
fn nothing() {
    let x: Option<u32> = None;

    x.unwrap();
}

#[test]
fn ignored() {
    let mut n = 0;

    tick(&mut n, 1);
    assert!(n == 1);
    (tick(&mut n, 2), 3).1;
    assert!(n == 12);

    if tick(&mut n, 3).by == 3 {
        assert!(n == 12);
    }

    assert!(n == 123);
}
