# Tests

A function with `#[test]` is a test. It has no parameters and no result, and passes if it returns:

```rust
fn half(n: u32) -> u32 { n / 2 }

#[test]
fn halves() {
    assert!(half(7) == 3);
}

#[test(panic)]
fn wrong() {
    assert!(half(1) == 1);
}
```

`#[test(panic)]` is for one that has to end the program: with `panic!()`, a failed check, or a
broken condition.

## Run them

```sh
lem test              # all of the package
lem test file.em      # those of one file and its modules
lem test -f half      # only those with `half` in their name
lem test -k           # all, also after one has failed
lem test -o:speed     # optimized, as a build is
```

```text
ok     halves
ok     wrong
2 passed, 0 failed
```

- Tests stand next to what they test, in any file of `src/`. A build leaves them out.
- Each test is a process of its own, and several run at the same time. So one that ends badly does
  not disturb others, and none can rely on the order.
- What a test prints is only shown if it fails.
- `lem test` ends with 1 if one has failed.

Functions that only tests need get `#[when(test)]`:

```rust
#[when(test)]
fn sample() -> [u32; 3] { [1, 2, 3] }

#[test]
fn samples() {
    assert!(sample()[2] == 3);
}
```

Write a test for each error that you expect from outside, and leave to the compiler what it can
prove: a function with [`#[no_panic]`](../language/conditions.md#no-panics) needs no test for its
indices.

## Measurements

A function with `#[bench]` is measured by `lem bench`, which tells how long one call takes:

```rust
fn sum(n: u64) -> u64 {
    let mut all = 0u64;

    for i in 0..n { all = all +% i *% i; }

    all
}

#[bench]
fn sums() {
    assert!(sum(100_000) != 0);
}

#[test]
fn small() {
    assert!(sum(3) == 5);
}
```

```sh
lem bench
lem bench -f sums -o:aggressive
```

The optimizer removes work whose result nobody uses, so use it, as this `assert!` does. Compare two
versions in turns and on an idle computer, as times differ from run to run.
