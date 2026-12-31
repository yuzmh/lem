use alloc::{Arc, Rc};
use std::thread;

fn not_for_threads() {
    let a = Arc::new(Rc::new(1));

    thread::both(|| **a, || 2); //! other threads cannot have a
}

fn counted() {
    let a = Arc::new(1);
    let r;

    {
        let b = a.clone();

        r = &*b;
    } //! `b` cannot change

    assert!(*r == 1);
}

fn gone_parent() {
    let weak;

    {
        let x = 1u32;
        let all = Rc::new(&x);

        weak = all.weak();
    } //! `x` cannot end here

    assert!(weak.get().some());
}

fn main() {}
