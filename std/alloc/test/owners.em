use alloc::{Box, Rc};

struct Bell {
    rung: *mut u32,
}

impl Drop for Bell {
    fn drop(&mut self) {
        #[unsafe(mem)] {
            *self.rung += 1;
        }
    }
}

enum Tree {
    Leaf(u32),
    Fork(Box<Tree>, Box<Tree>),
}

fn sum(t: &Tree) -> u32 {
    match t {
        Tree::Leaf(n) => *n,
        Tree::Fork(a, b) => sum(a.get()) + sum(b.get()),
    }
}

#[test]
fn a_type_that_has_itself() {
    let leaf = |n: u32| Box::new(Tree::Leaf(n));
    let t = Tree::Fork(leaf(1), Box::new(Tree::Fork(leaf(2), leaf(3))));

    same!(sum(&t), 6);
}

#[test]
fn a_box_gives_its_value_back() {
    let mut n = 0;

    {
        let bell = Box::new(Bell { rung: &mut n as *mut u32 }).into();

        same!(n, 0);
    }

    same!(n, 1);
}

#[test]
fn a_box_changes() {
    let mut b = Box::new(20);

    *b.getmut() += 1;
    same!(b.clone(), Box::new(21));
}

#[test]
fn the_last_owner_ends_the_value() {
    let mut n = 0;
    let a = Rc::new(Bell { rung: &mut n as *mut u32 });

    {
        let b = a.clone();

        same!(a.owners(), 2);
        assert!(a.issame(&b));
    }

    same!(n, 0);
    same!(a.owners(), 1);
}

#[test]
fn only_one_owner_can_change() {
    let mut a = Rc::new(1);

    *a.getmut().get() = 2;

    let b = a.clone();

    assert!(a.getmut().isnone());
    same!(*b.get(), 2);
}
