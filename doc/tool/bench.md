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

```text
ok     bench/all::sums                             312.500 ns  ±  2 %
```

The time is that in the middle of five rounds. `±` says how far they are apart: half of the
difference between the shortest and the longest, in percent of the time. With a high number, the
computer was busy with other things, so measure again. A bench whose result is `kept` from the last
time did not run, as nothing has changed; `-y` runs it.

`keep(x)` returns `x`, and the optimizer knows nothing about it. So it neither computes the result
while the program is compiled, nor leaves out work whose result nobody uses.

Compare two versions in turns and on an idle computer, as times differ from run to run.

How to make programs faster is on the page of [performance](perf.md).

Next: [Cache](cache.md).
