// A program that calls through the address of a function.

#[inline(never)]
fn one(x: u32) -> u32 {
    x ^ 21
}

#[inline(never)]
fn same(x: u32) -> u32 {
    x ^ 21
}

#[inline(never)]
fn twice(f: fn(u32) -> u32, x: u32) -> u32 {
    f(x) + f(x + 1)
}

fn main() {
    println!(twice(one, 1) + twice(same, 2));
}
