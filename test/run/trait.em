// Traits, impls for many types, and objects.

trait Area {
    fn area(&self) -> u32;
    fn twice(&self) -> u32 {
        self.area() * 2
    }

    fn grow(&mut self, by: u32);
}

struct Square {
    side: u32,
}

struct Rect {
    w: u32,
    h: u32,
}

impl Area for Square {
    fn area(&self) -> u32 {
        self.side * self.side
    }

    fn grow(&mut self, by: u32) {
        self.side += by;
    }
}

impl Area for Rect {
    fn area(&self) -> u32 {
        self.w * self.h
    }

    fn twice(&self) -> u32 {
        self.w * self.h * 2
    }

    fn grow(&mut self, by: u32) {
        self.w += by;
    }
}

fn total(all: &[&dyn Area]) -> u32 {
    let mut sum = 0;

    for a in all {
        sum += a.area() + a.twice();
    }

    sum
}

fn grown(a: &mut dyn Area) -> u32 {
    a.grow(1);
    a.area()
}

#[test]
fn objects() {
    let mut a = Square { side: 3 };
    let b = Rect { w: 2, h: 5 };

    assert!(total(&[&a, &b]) == 57);
    assert!(grown(&mut a) == 16 && a.side == 4);
}

// Traits of our own, for tuples, arrays and many types at once.
trait Size {
    fn sum(&self) -> u64;
}

impl Size for int {
    fn sum(&self) -> u64 {
        *self as u64
    }
}

impl Size for (A, B) {
    fn sum(&self) -> u64 {
        self.0.sum() + self.1.sum()
    }
}

impl Size for [T; N] {
    fn sum(&self) -> u64 {
        let mut all = N as u64 * 100;

        for x in self {
            all = all +% x.sum();
        }

        all
    }
}

#[test]
fn heads() {
    assert!((1u8, 2u32).sum() == 3 && [1u8, 2, 3].sum() == 306);
    assert!(([1u16], (4i32, 5u64)).sum() == 110);
}

struct Half {
    n: u32,
}

impl From<f32> for Half {
    fn from(x: f32) -> Half {
        Half { n: (x / 2.0) as u32 }
    }
}

#[test]
fn from_floats() {
    assert!(Half::from(9.0f32).n == 4);
}

const fn isfine(_: (), k: u32) -> bool {
    k > 1
}

trait Part {
    #[pre(isfine(none, k))]
    fn part(&self, none: (), k: u32) -> u32;
}

impl Part for Half {
    fn part(&self, _: (), k: u32) -> u32 {
        self.n / k
    }
}

#[test]
fn empty_parameters() {
    let part: &dyn Part = &Half { n: 8 };

    assert!(part.part((), 2) == 4);
}
