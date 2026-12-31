use alloc::box::Box;

struct Node {
    x: u32,
    next: Option<Box<Node>>,
}

fn node() -> Node {
    Node { x: 1, next: None }
}

fn middle() -> u32 {
    let mut n = node();
    let mut r = &mut n;
    let at = &mut r;
    let x = &mut (**at).x;

    (*r).x = 2; //! `r` cannot change, because it is borrowed with &mut
    *x
}

fn shared() -> u32 {
    let mut n = node();
    let mut r = &mut n;
    let at = &mut r;
    let x = &(**at).x;

    (*r).x = 2; //! `r` cannot change, because it is borrowed
    *x
}

fn first() -> u32 {
    let mut n = node();
    let mut m = node();
    let mut at = &mut n;
    let x = &mut at.x;

    at = &mut m;
    at.x = 2;
    n.x = 3; //! `n.x` cannot change, because it is borrowed with &mut
    *x
}

fn ended() -> u32 {
    let mut m = node();
    let x;

    {
        let mut n = node();
        let mut at = &mut n;

        x = &mut at.x;
        at = &mut m;
    } //! `n` cannot change, because it is borrowed with &mut

    *x
}

fn walked(n: &mut Node) -> u32 {
    let mut at = n;
    let mut y = &mut at.x;

    loop {
        match &mut at.next {
            Some(x) => {
                y = &mut at.x;
                at = &mut **x;
            }
            None => break,
        }
    }

    at.x = 1; //! `at` cannot change, because it is borrowed with &mut
    *y
}

fn same(n: &mut Node) -> u32 {
    let mut at = n;
    let x = &mut at.x;

    at.x = 3; //! `at` cannot change, because it is borrowed with &mut
    *x
}
