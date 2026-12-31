// What operators call for types of the program.

struct Vec2 {
    x: i32,
    y: i32,
}

impl Add for Vec2 {
    fn add(self, other: Vec2) -> Vec2 {
        Vec2 {
            x: self.x + other.x,
            y: self.y + other.y,
        }
    }
}

impl Mul for Vec2 {
    fn mul(self, by: i32) -> Vec2 {
        Vec2 {
            x: self.x * by,
            y: self.y * by,
        }
    }
}

impl Neg for Vec2 {
    fn neg(self) -> Vec2 {
        Vec2 {
            x: -self.x,
            y: -self.y,
        }
    }
}

impl Equal for Vec2 {
    fn equal(&self, other: &Vec2) -> bool {
        self.x == other.x && self.y == other.y
    }
}

impl Order for Vec2 {
    fn order(&self, other: &Vec2) -> Ordering {
        (self.x <=> other.x).then(self.y <=> other.y)
    }
}

fn v(x: i32, y: i32) -> Vec2 {
    Vec2 { x, y }
}

#[test]
fn operators() {
    let mut a = v(1, 2) + v(3, 4) * 2;

    assert!(a == v(7, 10));
    assert!(a != v(7, 11));
    a += v(1, 1);
    assert!(-a == v(-8, -11));

    let b = v(1, 5);

    assert!(b < v(2, 0) && b < v(1, 6) && b >= v(1, 5) && !(b > v(1, 5)));
    assert!(b == v(1, 5));

    let r = &b;

    assert!(r == &v(1, 5));
}

#[test]
fn ordering() {
    assert!((1 <=> 2) == Less && (2.5 <=> 2.5) == Same && (-1i8 <=> -2i8) == Greater);
    assert!((200u8 <=> 100u8) == Greater);
    assert!((1 <=> 2).reverse() == Greater);
}

struct Grid {
    all: [u32; 6],
}

impl Index for Grid {
    fn index(&self, at: (usize, usize)) -> &u32 {
        &self.all[at.0 * 3 + at.1]
    }
}

impl IndexMut for Grid {
    fn index_mut(&mut self, at: (usize, usize)) -> &mut u32 {
        &mut self.all[at.0 * 3 + at.1]
    }
}

struct Two {
    grids: [Grid; 2],
}

impl Index for Two {
    fn index(&self, at: usize) -> &Grid {
        &self.grids[at]
    }
}

impl IndexMut for Two {
    fn index_mut(&mut self, at: usize) -> &mut Grid {
        &mut self.grids[at]
    }
}

#[test]
fn indices() {
    let mut g = Grid {
        all: [0, 1, 2, 3, 4, 5],
    };
    let i = 1usize;

    g[(1, i + 1)] = 9;
    g[(0, 0)] += g[(1, 0)] + 1;
    assert!(g[(1, 2)] == 9 && g[(0, 0)] == 4 && g.all[5] == 9);

    let mut t = Two {
        grids: [g, Grid { all: [7; 6] }],
    };

    t[1][(0, 1)] += t[0][(0, 0)];

    let last = &mut t[1][(1, 1)];

    *last = 1;
    assert!(t[1][(0, 1)] == 11 && t.grids[1].all[4] == 1);
}

#[test]
fn behind() {
    let (a, b) = (3u32, 3u32);
    let (x, y) = (&a, &b);
    let (p, q) = (&x, &y);
    let r = 3u32..9;

    assert!(x == y && p == q && x % 2 == 1 && r.start == 3 && r.end == 9);
    assert!(!(a > b && a < b) && !!(a == b || a > 9));
}
