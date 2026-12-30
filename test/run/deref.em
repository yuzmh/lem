// Types that stand for what is in them, and operators that change a value in place.

struct Own<T> {
    x: T,
}

impl Deref for Own<T> {
    fn deref(&self) -> &T {
        &self.x
    }
}

impl DerefMut for Own<T> {
    fn deref_mut(&mut self) -> &mut T {
        &mut self.x
    }
}

struct P {
    a: i32,
    b: i32,
}

impl P {
    fn sum(&self) -> i32 {
        self.a + self.b
    }

    fn up(&mut self) {
        self.a += 1;
    }
}

fn total(a: &[i32]) -> i32 {
    let mut n = 0;
    for x in a {
        n += *x;
    }
    n
}

struct List {
    all: [i32; 4],
    n: usize,
}

impl Deref for List {
    fn deref(&self) -> &[i32] {
        &self.all[..self.n]
    }
}

impl DerefMut for List {
    fn deref_mut(&mut self) -> &mut [i32] {
        &mut self.all[..self.n]
    }
}

impl AddAssign for List {
    fn add_assign(&mut self, x: i32) {
        self.all[self.n] = x;
        self.n += 1;
    }
}

fn clear(a: &mut [i32]) {
    for x in a {
        *x = 0;
    }
}

#[test]
fn boxes() {
    let mut p = Own {
        x: P { a: 1, b: 2 },
    };
    p.a = 5;
    p.up();
    p.b += 1;
    assert!(p.sum() == 9 && (*p).a == 6);
    let mut n = Own { x: Own { x: 3 } };
    **n = 4;
    **n += 1;
    assert!(**n == 5);
}

#[test]
fn lists() {
    let mut l = List { all: [0; 4], n: 0 };
    l += 7;
    l += 8;
    l += 9;
    assert!(l.len() == 3 && l[1] == 8 && total(&l) == 24 && l[1..] == [8, 9]);
    l[0] = 1;
    for x in &mut l {
        *x *= 2;
    }
    let mut n = 0;
    for x in &l {
        n += *x;
    }
    assert!(n == 36);
    clear(&mut l);
    assert!(total(&l) == 0);
}
