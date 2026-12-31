//! Patterns, and leaving loops by name.

use alloc::str::Str;

enum Shape {
    Round(u32),
    Flat(u32),
    Full { n: u32, big: bool },
    Empty,
}

struct Point {
    x: u32,
    y: u32,
    z: u32,
}

struct Names {
    first: Str,
    last: Str,
}

fn ends(s: &[u32]) -> u32 {
    match s {
        [] => 0,
        [x] => *x,
        [x, .., y] => *x * 10 + *y,
    }
}

fn sum(s: &[u32]) -> u32 {
    match s {
        [] => 0,
        [x, rest @ ..] => *x + sum(rest),
    }
}

fn inner(s: &[u32]) -> usize {
    match s {
        [_, all @ .., _] => all.len(),
        _ => 100,
    }
}

fn split(s: &mut [u32]) {
    if let [a, rest @ ..] = s {
        *a += 1;

        for r in rest {
            *r += 10;
        }

        *a += 1;
    }
}

fn swap(s: &mut [u32]) {
    if let [a, .., b] = s {
        let old = *a;

        *a = *b;
        *b = old;
    }
}

#[test]
fn lists() {
    assert!(ends(&[]) == 0 && ends(&[4]) == 4 && ends(&[1, 2, 3]) == 13);
    assert!(sum(&[1, 2, 3, 4]) == 10);
    assert!(inner(&[1, 2, 3, 4]) == 2 && inner(&[1, 2]) == 0 && inner(&[1]) == 100);

    let mut a = [1u32, 2, 3];
    let [x, _, z] = a;

    split(&mut a);
    assert!(a == [3, 12, 13] && x == 1 && z == 3);
    swap(&mut a);
    assert!(a == [13, 12, 3]);

    let names = [Some(Str::from("two")), None];

    match &names {
        [Some(s), None] => assert!(s.len() == 3),
        _ => panic!(),
    }
}

fn size(s: &Shape) -> u32 {
    match s {
        Round(n) | Flat(n) | Full { n, .. } => *n,
        Empty => 100,
    }
}

fn deep(s: Option<Shape>) -> u32 {
    match s {
        Some(Round(n) | Flat(n)) => n,
        Some(Full { n, big: true }) => n + 1,
        Some(Full { .. } | Empty) => 50,
        None => 7,
    }
}

fn owned(s: Result<Str, Str>) -> usize {
    match s {
        Ok(x) | Err(x) => x.len(),
    }
}

#[test]
fn several() {
    assert!(size(&Round(3)) == 3 && size(&Full { n: 4, big: false }) == 4 && size(&Empty) == 100);
    assert!(deep(Some(Flat(4))) == 4 && deep(Some(Empty)) == 50 && deep(None) == 7);
    assert!(deep(Some(Full { n: 1, big: true })) == 2);
    assert!(owned(Ok(Str::from("a"))) == 1 && owned(Err(Str::from("abc"))) == 3);
}

fn range(x: u8) -> u8 {
    match x {
        ..=9 => 1,
        10..100 => 2,
        100.. => 3,
    }
}

fn sign(x: i8) -> i8 {
    match x {
        -128..0 => -1,
        0 => 0,
        1..=127 => 1,
    }
}

fn named(x: u32) -> u32 {
    match x {
        n @ 1..=9 => n * 2,
        n @ (10 | 20) => n,
        _ => 0,
    }
}

#[test]
fn numbers() {
    assert!(range(9) == 1 && range(10) == 2 && range(100) == 3 && range(255) == 3);
    assert!(sign(-128) == -1 && sign(0) == 0 && sign(127) == 1);
    assert!(named(3) == 6 && named(20) == 20 && named(11) == 0);
}

fn next(x: Option<u32>) -> u32 {
    let Some(x) = x else {
        return 99;
    };

    x + 1
}

fn given(x: Option<Str>) -> Str {
    let Some(x) = x else {
        return Str::from("none");
    };

    x
}

fn chain(a: Option<u32>, b: Option<u32>) -> u32 {
    if let Some(x) = a && x > 2 && let Some(y) = b && y < x {
        x * 10 + y
    } else if a == None || b == None {
        1
    } else {
        2
    }
}

#[test]
fn conditions() {
    assert!(next(None) == 99 && next(Some(4)) == 5);
    assert!(given(Some(Str::from("hey"))).len() == 3 && given(None).len() == 4);
    assert!(chain(Some(5), Some(3)) == 53 && chain(None, None) == 1);
    assert!(chain(Some(1), Some(1)) == 2);

    /* What the pattern names is not there without it.  */
    let x = 7u32;
    let a: Option<u32> = None;

    assert!(if let Some(x) = a { x } else { x + 1 } == 8);
}

fn leaving() -> u32 {
    let mut n = 0u32;

    'outer: for i in 0..10 {
        let mut j = 0;

        while true {
            if j == i {
                continue 'outer;
            }

            if i == 5 {
                break 'outer;
            }

            n += 1;
            j += 1;
        }
    }

    n
}

fn found() -> u32 {
    'a: loop {
        let mut i = 0u32;

        loop {
            i += 1;

            if i == 7 {
                break 'a i * 2;
            }
        }
    }
}

fn staged(x: u32) -> u32 {
    'b: {
        if x > 5 {
            break 'b 1;
        }

        if x > 2 {
            break 'b 2;
        }

        3
    }
}

#[test]
fn labels() {
    assert!(leaving() == 10 && found() == 14);
    assert!(staged(9) == 1 && staged(3) == 2 && staged(0) == 3);
}

#[test]
fn others() {
    let p = Point { x: 1, y: 2, z: 3 };
    let q = Point { y: 9, ..p };

    assert!(q.x == 1 && q.y == 9 && q.z == 3 && p.y == 2);

    let a = Names { first: Str::from("ab"), last: Str::from("b") };
    let b = Names { first: Str::from("c"), ..a };

    assert!(b.first.len() == 1 && b.last.len() == 1);
}

#[test]
fn texts() {
    assert!(r"a\n" == "a\\n" && r#"say "x""# == "say \"x\"");
    assert!("one \
             two" == "one two");
}

struct Size {
    w: u32,
    h: u32,
}

fn area(Size { w, h }: Size, (a, b): (u32, u32), _: bool, [x, .., mut y]: [u32; 3]) -> u32 {
    y += 1;
    w * h + a * b + x + y
}

#[test]
fn parameters() {
    assert!(area(Size { w: 2, h: 3 }, (4, 5), true, [1, 9, 2]) == 30);
}

const LIMIT: u32 = 7;

fn known(x: u32) -> u32 {
    match x {
        0 => 1,
        LIMIT => 2,
        _ => 3,
    }
}

#[test]
fn constants() {
    assert!(known(0) == 1 && known(7) == 2 && known(8) == 3);
}

fn side(x: (bool, Option<u32>)) -> u32 {
    match x {
        (true, Some(n)) => n,
        (false, _) => 1,
        (_, None) => 2,
    }
}

fn near(x: u8) -> u32 {
    match x {
        1..=99 => 1,
        0 | 100..=255 => 2,
    }
}

// The last arm has no test of its own, but the names of its patterns differ.
fn either(x: &Result<u32, u32>, swap: bool) -> u32 {
    match (x, swap) {
        (Ok(n), true) => *n + 100,
        (Ok(n), false) | (Err(n), _) => *n,
    }
}

#[test]
fn last_arms() {
    assert!(side((true, Some(7))) == 7 && side((false, Some(7))) == 1 && side((true, None)) == 2);
    assert!(near(0) == 2 && near(1) == 1 && near(99) == 1 && near(100) == 2 && near(255) == 2);
    assert!(either(&Ok(1), true) == 101 && either(&Ok(2), false) == 2);
    assert!(either(&Err(3), true) == 3 && either(&Err(4), false) == 4);
}

// Compares again behind a choice that became a switch.
#[inline(never)]
fn again(x: u32) -> u32 {
    match x {
        1 => 10,
        3 => 30,
        5 => 50,
        7 => 70,
        _ => {
            let is_three = x == 3;
            let is_five = x == 5;

            x + is_three as u32 + is_five as u32
        },
    }
}

#[test]
fn a_choice_compares_again() {
    assert!(again(1) == 10 && again(3) == 30 && again(5) == 50);
    assert!(again(7) == 70 && again(8) == 8);
}

const HELP: &str = "help";

fn command(text: &str) -> u32 {
    match text {
        "" => 0,
        HELP | "-h" => 1,
        "run" => 2,
        _ => 3,
    }
}

#[test]
fn text_patterns() {
    let words = ["", "help", "-h", "run", "runs"];
    let mut sum = 0u32;

    for word in &words {
        sum = sum * 10 + command(*word);
    }

    assert!(sum == 1123);
    assert!(if let Some("a") = Some("a") { true } else { false });
    assert!(if let ("a", 2) = ("b", 2) { false } else { true });

    let owned = Str::from("run");

    assert!(match &*owned { "run" => true, _ => false });
}
