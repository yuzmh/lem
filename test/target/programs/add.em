use alloc::{Bump, Vec};

#[global]
static MEMORY: Bump<65536> = Bump::new();

#[export]
fn sum(n: i32) -> i32 {
    let mut v = Vec::<i32>::new();

    for i in 0..n { v.push(i); }

    let mut all = 0;

    for x in v.all() { all += *x; }

    all
}
