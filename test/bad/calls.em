// What `dyn mut fn` keeps from going wrong.

use alloc::Box;
use alloc::Str;
use alloc::Vec;

fn shared(f: &dyn mut fn()) {
    f(); //! cannot change
}

fn fixed(f: Box<dyn mut fn()>) {
    f(); //! cannot change
}

fn once() -> Box<dyn mut fn() -> Str> {
    let s = Str::from("x");

    Box::new(|| s) //! this closure can only be called once
}

fn narrower(f: &mut dyn mut fn()) -> &dyn fn() {
    f //! expected
}

fn still_borrowed() {
    let mut n = 0u32;
    let mut f: Box<dyn mut fn()> = Box::new(|| n += 1);

    f();
    n = 2; //! `n` cannot change, because it is borrowed
    f();
}

fn keeps() {
    let mut all = Vec::<&u32>::new();
    let mut f: Box<dyn mut fn(&u32)> = Box::new(|x| all.push(x));

    {
        let n = 3;

        f(&n);
    } //! `n` cannot end here, because it is borrowed
}
