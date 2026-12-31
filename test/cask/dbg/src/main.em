enum Shape { Dot, Box { w: u8, name: &str } }

#[inline(never)]
fn show(s: Shape, all: &[u32], i: usize) -> u32 {
    let first = all[0];

    first + all[i]
}

fn main() { show(Shape::Box { w: 3, name: "abc" }, &[7, 8], five()); }
fn five() -> usize { 5 }
