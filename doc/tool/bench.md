# Measurements

On this page: measuring how long a function takes.

A function with `#[bench]` is measured by `melo bench`, which tells how long one call takes. They
stand in the folder `bench/`, or next to what they measure:

```rust
use core::mem::keep;

fn sum(n: u64) -> u64 {
    let mut all = 0u64;

    for i in 0..n {
        all += i * i;
    }

    all
}

#[bench]
fn sums() {
    keep(sum(keep(1000)));
}
```

```sh
melo bench
melo bench -f sums -a native
```

`keep(x)` returns `x`, and the optimizer knows nothing about it. So it neither computes the result
while the program is compiled, nor leaves out work whose result nobody uses.

Compare two versions in turns and on an idle computer, as times differ from run to run.

How to make programs faster is on the page of [performance](perf.md).

Next: [Cache](cache.md).
