// Arms with a condition that move their value, and elements that leave their array.

use alloc::box::Box;
use alloc::vec::Vec;

static DROPS: Atomic<u32> = Atomic::new(0);

struct Loud(u32);

impl Drop for Loud {
    fn drop(&mut self) {
        DROPS.add(self.0, SeqCst);
    }
}

fn eat(x: Loud) -> u32 {
    x.0
}

fn drops() -> u32 {
    DROPS.swap(0, SeqCst)
}

enum Tree {
    Leaf,
    Node(Box<Tree>, u32, Box<Tree>),
    Many(Vec<Tree>),
}

fn sum(t: &Tree) -> u32 {
    match t {
        Leaf => 0,
        Node(a, x, b) => sum(a) + *x + sum(b),
        Many(v) => v.len() as u32,
    }
}

fn into(t: Tree) -> u32 {
    match t {
        Node(a, x, _) if x > 5 && sum(&a) == 3 => sum(&a) + 100,
        Many(mut v) if v.len() == 2 => {
            v.push(Tree::Leaf);
            v.len() as u32
        }
        Many(v) if {
            let f = || v.len();

            f() == 1
        } => 50 + v.len() as u32,
        all if sum(&all) == 9 => {
            let x = all;

            sum(&x) + 1
        }
        Node(_, x, b) => sum(&b) + x,
        Many(_) => 77,
        Leaf => 0,
    }
}

fn leaf(n: u32) -> Box<Tree> {
    Box::new(Tree::Node(Box::new(Tree::Leaf), n, Box::new(Tree::Leaf)))
}

fn many(n: u32) -> Tree {
    let mut v = Vec::new();

    for i in 0..n {
        v.push(Tree::Leaf);
    }

    Tree::Many(v)
}

#[test]
fn conditions() {
    assert!(into(Tree::Node(leaf(3), 9, leaf(1))) == 103);
    assert!(into(Tree::Node(leaf(4), 9, leaf(1))) == 10);
    assert!(into(Tree::Node(leaf(4), 4, leaf(1))) == 10);
    assert!(into(many(0)) == 77 && into(many(1)) == 51 && into(many(2)) == 3);
}

#[test]
fn elements() {
    {
        let [a, b, c] = [Loud(1), Loud(10), Loud(100)];

        assert!(eat(c) == 100 && drops() == 100 && a.0 + b.0 == 11);
    }

    assert!(drops() == 11);

    {
        let [first, .., last] = [Loud(1), Loud(10), Loud(100), Loud(1000)];

        assert!(drops() == 110 && first.0 == 1 && last.0 == 1000);
    }

    assert!(drops() == 1001);

    let [[p, _], q] = [[Loud(1), Loud(2)], [Loud(4), Loud(8)]];

    assert!(drops() == 2 && p.0 == 1 && q[1].0 == 8);
}

#[test]
fn both() {
    let r = match Some([Loud(1), Loud(2)]) {
        Some([a, b]) if a.0 == 2 => eat(b),
        Some([_, b]) if b.0 == 2 => {
            assert!(drops() == 1);
            eat(b)
        }
        _ => 9,
    };

    assert!(r == 2 && drops() == 2);
}
