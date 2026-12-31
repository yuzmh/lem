// Closures that leave through all kinds of values, and types that only follow
// from what comes later.

use alloc::Box;

struct Held {
    f: Box<dyn fn(u32) -> u32>,
    n: u32,
}

fn by_if(c: bool, n: u32) -> Box<dyn fn(u32) -> u32> {
    if c {
        Box::new(|x| x + n)
    } else {
        Box::new(|x| x * n)
    }
}

fn by_match(k: u32, n: u32) -> Box<dyn fn(u32) -> u32> {
    match k {
        0 => Box::new(|x| x + n),
        _ => Box::new(|x| x - n),
    }
}

fn by_field(n: u32) -> Held {
    Held { f: Box::new(|x| x + n), n }
}

fn by_tuple(n: u32) -> (u32, Box<dyn fn(u32) -> u32>) {
    (n, Box::new(|x| x + n))
}

fn by_attribute(n: u32) -> Box<dyn fn(u32) -> u32> {
    #[allow(unused)]
    {
        Box::new(|x| x + n)
    }
}

#[test]
fn closures() {
    assert!((by_if(true, 2))(3) == 5 && (by_if(false, 2))(3) == 6);
    assert!((by_match(0, 2))(3) == 5 && (by_match(1, 2))(3) == 1);

    let h = by_field(4);
    let (n, f) = by_tuple(5);

    assert!((h.f)(1) == 5 && h.n == 4 && f(1) == 6 && n == 5);
    assert!((by_attribute(6))(1) == 7);
}

trait Named {
    fn id(&self) -> u32;
}

trait Shape: Named {
    fn area(&self) -> u32;
}

struct Dot {}

impl Named for Dot {
    fn id(&self) -> u32 {
        7
    }
}

impl Shape for Dot {
    fn area(&self) -> u32 {
        0
    }
}

fn idof<T: Named>(x: &T) -> u32 {
    x.id()
}

#[test]
fn objects() {
    let d = Dot {};
    let s: &dyn Shape = &d;

    assert!(s.id() == 7 && idof(s) == 7 && s.area() == 0);
}

extern "C" {
    fn snprintf(to: *mut u8, n: usize, form: *const u8, ...) -> i32;
}

#[test]
fn many_values() {
    let mut text = [0u8; 16];
    let form = "%d %.1f %c\0";
    let n = #[unsafe(ffi)]
    snprintf(&mut text[0] as *mut u8, 16, &form.bytes()[0] as *const u8, 5u8, 1.5f32, 'x' as u8);

    assert!(n == 7 && text[0] == '5' as u8 && text[4] == '5' as u8);
    assert!(text[6] == 'x' as u8);
}

fn later(c: bool) -> u32 {
    let mut v = None;

    #[allow(unused)]
    let start = 1u32;

    if c {
        for i in 0..3u32 {
            v = Some(i);
        }
    } else {
        while v.is_none() {
            v = Some(start);
        }
    }

    match v {
        Some(n) => n,
        None => 9,
    }
}

#[test]
fn types_from_later() {
    assert!(later(true) == 2 && later(false) == 1);
}
