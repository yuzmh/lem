// References to values that a block, a branch or a macro makes.

use alloc::Str;

macro text(x: Expr) -> Expr {
    quote {
        {
            let mut s = Str::new();

            s += $x;
            s
        }
    }
}

fn len(s: &str) -> usize {
    s.len()
}

fn count(s: &[u8]) -> usize {
    s.len()
}

fn first(s: &mut [u8]) -> u8 {
    s[0] += 1;
    s[0]
}

fn some(s: &Option<u8>) -> bool {
    s.some()
}

fn same(s: &u8) -> u8 {
    *s
}

#[test]
fn texts() {
    let n = 1;

    assert!(len(&text!("ab")) == 2 && len(&{ Str::from("abc") }) == 3);
    assert!(len(&if n == 1 { Str::from("abc") } else { Str::new() }) == 3);
    assert!(len(&match n { 1 => Str::from("abc"), _ => Str::new() }) == 3);
}

#[test]
fn others() {
    let n = 1;

    assert!(count(&{ [1u8, 2, 3] }) == 3 && first(&mut { [1u8, 2] }) == 2);
    assert!(!some(&{ None }) && some(&if n == 1 { Some(3) } else { None }));
    assert!(same(&{ 3 }) == 3 && same(&match n { 1 => 5, _ => 6 }) == 5);
}
