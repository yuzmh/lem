use alloc::{Rc, Vec};
use std::{sync::{Channel, Lock, Once}, thread};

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

fn locked_count() {
    let l = Lock::new(Rc::new(1));

    thread::both(|| **l.lock(), || 2); //! other threads cannot have a
}

static SHARED: Once<Rc<u32>> = Once::new(); //! other threads cannot have a

fn sent_count() {
    let c = Channel::new();

    thread::both(|| c.send(Rc::new(1)), || 2); //! other threads cannot have a
}

fn guard_leaves() {
    let l = Lock::new(5u32);
    let g = l.lock();

    thread::both(|| *g, || 2); //! other threads cannot have a
}

fn value_outlives_turn() {
    let l = Lock::new(5u32);
    let r;

    {
        let g = l.lock();

        r = &*g;
    } //! `g` cannot change

    assert!(*r == 5);
}

fn turn_outlives_lock() {
    let g;

    {
        let l = Lock::new(5u32);

        g = l.lock();
    } //! `l` cannot change

    assert!(*g == 5);
}

fn kept_in_lock() {
    let first = 1u32;
    let l = Lock::new(&first);

    {
        let x = 2u32;

        *l.lock() = &x;
    } //! `x` cannot end here

    assert!(**l.lock() == 2);
}

fn kept_in_channel() {
    let c = Channel::<&u32>::new();

    {
        let x = 2u32;

        c.send(&x);
    } //! `x` cannot end here

    assert!(c.recv().some());
}

fn kept_in_once() {
    let o = Once::<&u32>::new();

    {
        let x = 2u32;
        let r = &x;

        o.get(|| r);
    } //! `x` cannot end here

    assert!(**o.get(|| &0) == 2);
}

fn kept_by_a_thread() {
    let l = Lock::new(&0u32);

    thread::both(
        || {
            let x = 1u32;

            *l.lock() = &x;
        }, //! `x` cannot end here
        || 0,
    );

    assert!(**l.lock() == 1);
}
