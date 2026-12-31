use alloc::{Rc, Vec};
use std::thread;

fn shared_count() {
    let a = Rc::new(1);

    thread::both(|| *a, || 2); //! other threads cannot have a
}

fn change_together() {
    let mut n = 0;

    thread::each(2, |i| n += i); //! this cannot change
}

fn twice() {
    let mut n = 0;

    thread::both(|| n += 1, || n += 1); //! `n` cannot change
}

fn gone() -> Vec<&u32> {
    let mut all = Vec::new();

    all.push(1u32);
    thread::each(1, |i| &all[i])
} //! `all` cannot change

fn popped() {
    let mut all = Vec::new();
    let mut n = 3;

    all.push(&n);

    let x = all.pop().get();

    n = 4; //! `n` cannot change
    assert!(*x == 3);
}
