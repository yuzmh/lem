// The example that LEM began with.
#![enable(f16, f128)]
#![disable(asm, f80)]

static LIMIT: u32 = 1024;

type Percent = u8 where self <= 100;
type Index<N: usize> = usize where self < N;

#[inv(self.len <= self.cap)]
struct Buffer<T> {
    ptr: *mut T,
    len: usize,
    cap: usize,
}

impl Buffer<T> {
    fn len(&self) -> usize {
        self.len
    }

    fn capacity(&self) -> usize {
        self.cap
    }
}

#[inline]
#[pure]
#[pre(b != 0)]
fn div(a: u32, b: u32) -> u32 {
    a / b
}

const fn square(x: u32) -> u32 {
    x * x
}

fn sum(r: Range<u32>) -> u64 {
    let mut acc = 0u64;

    for i in r {
        acc += i as u64;
    }

    acc
}

fn main() -> i32 {
    let n = sum(0..100);

    if n == 4950 && square(9) == 81 && div(10, 3) == 3 {
        0
    } else {
        1
    }
}
