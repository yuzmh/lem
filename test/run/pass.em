// How values go into functions and out of them.

struct Two {
    x: f32,
    y: f32,
}

struct Mixed {
    a: u8,
    b: f64,
    c: bool,
}

struct Three {
    a: u64,
    b: u64,
    c: u64,
}

struct Many {
    a: u8,
    b: u16,
    c: u8,
    d: u32,
    e: u8,
}

struct Refs {
    to: &mut [u32],
    from: &[u32],
}

enum Shape {
    Dot,
    Circle(f64),
    Box(u32, u32),
    Text(&str),
}

#[packed]
struct Tight {
    a: u8,
    b: Option<&u32>,
    c: u32,
}

#[inline(never)]
fn two(p: Two) -> Two {
    Two { x: p.y, y: p.x }
}

#[inline(never)]
fn mixed(p: Mixed) -> Mixed {
    Mixed {
        a: p.a + 1,
        b: p.b * 2.0,
        c: !p.c,
    }
}

#[inline(never)]
fn three(p: Three) -> Three {
    Three {
        a: p.b,
        b: p.c,
        c: p.a,
    }
}

#[inline(never)]
fn many(p: Many) -> Many {
    Many {
        a: p.e,
        b: p.b + 1,
        c: p.a,
        d: p.d + 1,
        e: p.c,
    }
}

#[inline(never)]
fn fill(r: Refs) {
    for i in 0..r.to.len() {
        r.to[i] = r.from[i] + 1;
    }
}

#[inline(never)]
fn next(s: Shape) -> Shape {
    match s {
        Dot => Shape::Circle(1.5),
        Circle(r) => Shape::Box(r as u32, 7),
        Box(a, b) => Shape::Text(if a < b { "less" } else { "more" }),
        Text(_) => Shape::Dot,
    }
}

#[inline(never)]
fn size(s: &Shape) -> f64 {
    match s {
        Dot => 0.0,
        Circle(r) => *r,
        Box(a, b) => (*a * *b) as f64,
        Text(t) => t.len() as f64,
    }
}

#[inline(never)]
fn tight(p: Tight) -> Tight {
    Tight {
        a: p.a + 1,
        b: if p.a > 1 { None } else { p.b },
        c: p.c + 1,
    }
}

#[inline(never)]
fn floats(all: [f32; 4]) -> [f32; 4] {
    [all[3], all[2], all[1], all[0]]
}

#[test]
fn structs() {
    let p = two(Two { x: 1.0, y: 2.0 });
    let m = mixed(Mixed {
        a: 1,
        b: 1.5,
        c: false,
    });
    let mut t = Three { a: 1, b: 2, c: 3 };

    for _ in 0..4 {
        t = three(t);
    }

    let k = many(Many {
        a: 1,
        b: 2,
        c: 3,
        d: 4,
        e: 5,
    });

    assert!(p.x == 2.0 && p.y == 1.0);
    assert!(m.a == 2 && m.b == 3.0 && m.c);
    assert!(t.a == 2 && t.b == 3 && t.c == 1);
    assert!(k.a == 5 && k.b == 3 && k.c == 1 && k.d == 5 && k.e == 3);
    assert!(floats([1.0, 2.0, 3.0, 4.0])[0] == 4.0);
}

#[test]
fn references_in_a_struct() {
    let mut to = [0u32; 3];

    fill(Refs {
        to: &mut to,
        from: &[1, 2, 3],
    });

    assert!(to[0] == 2 && to[2] == 4);
}

#[test]
fn enums() {
    let mut s = Shape::Dot;
    let mut all = 0.0;

    for _ in 0..4 {
        s = next(s);
        all += size(&s);
    }

    assert!(all == 12.5);
}

#[test]
fn through_a_pointer() {
    let turn: fn(Three) -> Three = three;
    let flip: fn(Two) -> Two = two;

    assert!(turn(Three { a: 1, b: 2, c: 3 }).a == 2 && flip(Two { x: 1.0, y: 2.0 }).x == 2.0);
}

#[test]
fn any_address() {
    let x = 7u32;
    let p = tight(Tight {
        a: 1,
        b: Some(&x),
        c: 3,
    });

    assert!(p.a == 2 && p.c == 4);

    match p.b {
        Some(at) => assert!(*at == 7),
        None => assert!(false),
    }

    let q = tight(p);

    assert!(q.c == 5);

    match q.b {
        Some(_) => assert!(false),
        None => {}
    }
}

struct Port {
    at: usize,
}

#[inline(never)]
fn peek(p: Port) -> u32 {
    #[unsafe(mem)]
    (p.at as *const u32).read()
}

#[inline(never)]
fn poke(p: Port, x: u32) {
    #[unsafe(mem)]
    (p.at as *mut u32).write(x);
}

// Nothing in the types tells that `peek` reads memory.
#[test]
fn address_in_a_number() {
    let mut x = 1u32;
    let at = &mut x as *mut u32 as usize;

    poke(Port { at }, 2);

    let one = peek(Port { at });

    poke(Port { at }, 3);

    assert!(one == 2 && peek(Port { at }) == 3);
}

#[inline(always)]
fn often(all: Three, n: u64) -> Three {
    let mut to = all;

    for i in 0..n {
        to.a += i;
        to.b += to.a;
        to.c += to.b % 7;
    }

    if n > 2 {
        to.b -= 1;
    }

    to
}

#[inline(always)]
fn down(n: u64) -> u64 {
    if n == 0 { 0 } else { 1 + down(n - 1) }
}

#[inline(always)]
fn even(n: u64) -> bool {
    n == 0 || odd(n - 1)
}

#[inline(always)]
fn odd(n: u64) -> bool {
    n > 0 && even(n - 1)
}

#[test]
fn always_in_the_caller() {
    let t = often(often(Three { a: 1, b: 2, c: 3 }, 3), 1);

    assert!(t.a == 4 && t.b == 12 && t.c == 18);
    assert!(down(20) == 20 && even(10) && odd(7));
}
