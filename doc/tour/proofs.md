# Proofs

On this page: `#[no_panic]`, how a proof works, and what to do when the compiler cannot find one.

## no_panic

`#[no_panic]` demands that a function cannot end the program. It makes nothing true by itself: the
compiler has to prove every check in the function, and in those that it calls. If it finds no proof
for one of them, the program does not compile.

```rust
#[no_panic]
fn middle(a: &[u8], low: usize, high: usize) -> u8 {
    if low < high && high <= a.len() {
        a[low + (high - low) / 2]
    } else {
        0
    }
}

#[test]
fn found() {
    assert!(middle(&[1, 2, 3], 0, 3) == 2);
}
```

The `if` gives the facts that the index needs. Without it:

```melo
#[no_panic]
fn get(a: &[u8], i: usize) -> u8 {
    a[i] // error: nothing proves that an index out of bounds never happens here
}

fn main() {}
```

## What helps

- Test the condition with `if`, and say what happens else.
- Move it to the caller, with [`pre`](contracts.md) or a [refinement](refine.md).
- Give a function that you call a `post`.
- Use `+%`, `-%` and `*%` where wrapping around is right.

```rust
#[no_panic]
fn sum(all: &[u32]) -> u64 {
    let mut n = 0u64;

    for x in all {
        n +%= *x as u64;
    }

    n
}

#[test]
fn summed() {
    assert!(sum(&[1, 2, 3]) == 6);
}
```

An `assert!` does not help, since it is a check itself.

## How the compiler proves

It walks through the function and collects facts: the branches that led to a place, checks that did
not fail, and the conditions of parameters and calls. It tries, from cheap to expensive:

1. the ranges of both sides: a `u8` is below 256;
2. chains of facts, such as `i < n` and `n <= a.len()`;
3. Z3, a solver, for conditions that you wrote, and for everything in `#[no_panic]`.

The solver has a limit counted in its own steps, not in time, so every computer gives the same
answer. Answers are kept in the [cache](../tool/cache.md).

Facts are about values that do not change. After a loop, only the loop condition and what does not
depend on it is known.

## Seeing what is left

`melo check -c file.me` lists the checks that stay for run time, with their places. It also lists
those in the standard casks.

```sh
melo check -c src/main.me
```

```text
chk.me:1:36: note: this index is out of bounds, unless this is checked at run time
```

## What a failed check does

It writes the place and the reason to the output for errors, and ends the program with `abort`. A
program can do something else with one function marked `#[panic]`. It gets the whole text.

```rust
#[panic]
fn stop(why: &str) {
    eprint!("sorry: ", why);
}

fn main() {}
```

- Use this to write a log, or to restart a device that has no system.
- If it returns, the program ends as before. It may have the result `never`.
- A check that fails inside it ends the program at once.
- Without a library for C, nothing is written if there is no such function.
- `melo test` does not use it.

Next: [Effects](effects.md).
