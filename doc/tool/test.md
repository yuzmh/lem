# Tests

On this page: writing and running tests.

A function with `#[test]` is a test. It has no parameters and no result, and passes if it returns:

```rust
fn half(n: u32) -> u32 {
    n / 2
}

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
broken condition. Such an end leaves no file with the memory of the program behind.

## Run them

```sh
melo test              # all of the cask
melo test file.me      # those of one file and its modules
melo test -f half      # only those with `half` in their name
melo test -o max       # optimized, as a build is
```

```text
ok     halves
ok     wrong
2 passed, 0 failed
```

- Tests stand next to what they test, in any file of `src/`. A build leaves them out.
- Those in the folder `test/` only see what is public, as other casks do. Each file there can `use`
  the cask by its name.
- Each test is a process of its own, and several run at the same time. So one that ends badly does
  not disturb others, and none can rely on the order.
- What a test prints is only shown if it fails.
- `melo test` ends with 1 if one has failed.
- If all were good and nothing has changed since, they do not run again, and show `kept` in place of
  `ok`. What counts is the program, and all files of the cask and its workspace, but for `out/` and
  hidden ones. `-y` runs them anyway, such as for a test that needs the network or the time, and so
  does `-p`. Tests of a single file always run.
- The variable `MELO` has the path of the compiler, for tests that run it.

Functions that only tests need get `#[when(test)]`. It holds in the cask that is tested, and not in
those that it needs:

```rust
#[when(test)]
fn sample() -> [u32; 3] {
    [1, 2, 3]
}

#[test]
fn samples() {
    assert!(sample()[2] == 3);
}
```

`dbg!(x)` writes `x` with its place and returns it, for looking while you write. Write a test for
each error that you expect from outside, and leave to the compiler what it can prove: a function
with [`#[no_panic]`](../tour/proofs.md) needs no test for its indices.

## Comparing

`same!(a, b)` and `differ!(a, b)` show both values if they fail, so they tell more than
`assert!(a == b)`:

```rust
#[test]
fn compared() {
    same!(6 * 7, 42);
    differ!("a", "b");
}
```

Next: [Measurements](bench.md).
