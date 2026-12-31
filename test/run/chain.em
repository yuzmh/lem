//! References that go along a chain.

use alloc::box::Box;

struct Node {
    x: u32,
    next: Option<Box<Node>>,
}

fn last(n: &mut Node) -> &mut Node {
    let mut at = n;

    loop {
        match &mut at.next {
            Some(x) => {
                at = &mut **x;
            }
            None => break,
        }
    }

    at
}

fn add(n: &mut Node, by: u32) {
    let mut at = n;

    at.x += by;

    while let Some(x) = &mut at.next {
        x.x += by;
        at = &mut **x;
    }
}

// What `x` borrows stays, although `at` leads to something else.
fn both(a: &mut Node, b: &mut Node) -> u32 {
    let mut at = a;
    let x = &mut at.x;

    at = b;
    at.x = 7;
    *x
}

#[test]
fn lists() {
    let mut n = Node { x: 1, next: Some(Box::new(Node { x: 2, next: None })) };
    let mut m = Node { x: 3, next: None };

    last(&mut n).x = 5;
    add(&mut n, 1);
    assert!(both(&mut n, &mut m) == 2 && m.x == 7 && last(&mut n).x == 6);
}
