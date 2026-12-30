// Option, Result, operators and comparisons.

struct Vec2 { x: i32, y: i32 }

impl Add for Vec2 {
    fn add(self, other: Vec2) -> Vec2 { Vec2 { x: self.x + other.x, y: self.y + other.y } }
}

impl Mul for Vec2 {
    fn mul(self, by: i32) -> Vec2 { Vec2 { x: self.x * by, y: self.y * by } }
}

impl Neg for Vec2 { fn neg(self) -> Vec2 { Vec2 { x: -self.x, y: -self.y } } }

impl Equal for Vec2 {
    fn equal(&self, other: &Vec2) -> bool { self.x == other.x && self.y == other.y }
}

impl Order for Vec2 {
    fn order(&self, other: &Vec2) -> Ordering { (self.x <=> other.x).then(self.y <=> other.y) }
}

fn v(x: i32, y: i32) -> Vec2 { Vec2 { x, y } }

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

#[test]
fn texts() {
    let a = "one";

    assert!(a == "one" && a != "two" && a < "two");
    assert!(a.bytes()[1] == 'n');
    assert!([1, 2] == [1, 2] && [1, 2] != [2, 1]);
}

fn find(a: &[u32], x: u32) -> Option<usize> {
    for i in 0..a.len() { if a[i] == x { return Some(i); } }

    None
}

fn half(n: u32) -> Result<u32, &str> { if n % 2 == 0 { Ok(n / 2) } else { Err("odd") } }

fn quarter(n: u32) -> Result<u32, &str> { Ok(half(half(n)?)?) }

#[test]
fn options() {
    let a = [4u32, 5, 6];

    assert!(find(&a, 6).get() == 2);
    assert!(find(&a, 7).isnone() && find(&a, 7).or(9) == 9);
    assert!(quarter(12).get() == 3 && quarter(6).iserr());

    let mut x = Some(5);

    assert!(x.take().get() == 5 && x.isnone());

    match quarter(6) { Err(t) => assert!(t == "odd"), Ok(_) => panic!() }
}

#[test]
fn blanket() {
    let n = 5u8;

    assert!(n.clone() == 5 && u8::default() == 0);
    assert!(3u32.hash(1) == 3u32.hash(1) && 3u32.hash(1) != 4u32.hash(1));
    assert!("ab".hash(0) != "ba".hash(0));
    assert!(bits::<u32>(1.0f32) == 0x3f800000);
}

const EVEN: bool = [1, 2] == [1, 2];
const LESS: Ordering = 1 <=> 2;

#[test]
fn known() { assert!(EVEN && LESS == Less); }
