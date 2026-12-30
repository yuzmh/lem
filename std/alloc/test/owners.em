use alloc::{list, Box, Rc, Vec};
use drops::{counted, Counted};

struct Point {
    x: i32,
}

impl Point {
    fn double(&self) -> i32 {
        self.x * 2
    }
}

#[test]
fn a_box_stands_for_its_value() {
    let mut b = Box::new(Point { x: 1 });

    b.x += 2;
    same!(b.x, 3);
    same!(b.double(), 6);

    let mut n = Box::new(1u64);

    *n += 1;
    same!(*n, 2);
    same!(n.clone().into(), 2);
    assert!(Box::new(1) == Box::new(1) && Box::new(1) < Box::new(2));
    same!(Box::<u8>::default().into(), 0);
}

#[test]
fn boxes_end_once() {
    let mut n = 0u32;
    let count = &mut n as *mut u32;

    {
        let a = Box::new(counted(count, 1));
        let b = Box::new(counted(count, 2));
        let out = b.into();

        same!(out.id, 2);
        same!(n, 0);
    }

    same!(n, 2);
}

enum Tree {
    Leaf(u32),
    Node(Box<Tree>, Box<Tree>),
}

impl Tree {
    fn sum(&self) -> u32 {
        match self {
            Leaf(n) => *n,
            Node(a, b) => a.sum() + b.sum(),
        }
    }
}

#[test]
fn trees() {
    let t = Tree::Node(Box::new(Tree::Leaf(1)), Box::new(Tree::Leaf(2)));

    same!(t.sum(), 3);
}

#[test]
fn several_owners() {
    let mut n = 0u32;
    let count = &mut n as *mut u32;

    {
        let mut a = Rc::new(counted(count, 7));

        assert!(a.get_mut().is_some());

        let b = a.clone();

        assert!(a.owners() == 2 && b.id == 7 && a.is_same(&b));
        assert!(a.get_mut().is_none());
    }

    same!(n, 1);
}

#[test]
fn shared_lists() {
    let a = Rc::new(list!(1, 2, 3));
    let b = a.clone();

    assert!(b.len() == 3 && b.contains(&2) && a == b);
    assert!(!a.is_same(&Rc::new(list!(1, 2, 3))));
}
