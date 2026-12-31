# Conditions

A program relies on more than types can say: a number is below 100, a list is not empty, one index
is before another. LEM lets you write this down. The compiler proves it, or checks it at run time.

## What is checked

| Condition     | Written as             | Has to hold                               |
| ------------- | ---------------------- | ----------------------------------------- |
| refinement    | `type T = U where ...` | for each value that becomes a `T`         |
| before a call | `#[pre(...)]`          | when the function is called               |
| after a call  | `#[post(...)]`         | when the function returns                 |
| invariant     | `#[inv(...)]`          | for each value of a struct, always        |
| assertion     | `assert!(...)`         | here                                      |
| native ones   | nothing                | overflows, divisions, shifts, and indices |

All of them go through the same three steps:

1. One that is proven costs nothing.
2. One that can never hold is an error, except for `assert!`.
3. All others are checked at run time, and end the program if they fail.

In a function with [`#[no_panic]`](#no-panics), step 3 is an error. Checks stay in all
[profiles](../tool/prof.md), since they are a part of what the program means.

## Refinements

A refinement is a number or a `bool` with a condition on `self`:

```rust
type Percent = u8 where self <= 100;
type Even = u32 where self % 2 == 0;

fn part(all: u32, p: Percent) -> u32 {
    all / 100 * p as u32
}

fn read() -> u8 {
    101
}

#[test]
fn refined() {
    let p: Percent = 40;
    let more = p + 10;

    assert!(part(500, 25) == 125 && more == 50);
}

#[test(panic)]
fn unknown() {
    let p: Percent = read();
}
```

- A value becomes a refinement where one is expected: in a `let`, a call, a field or a result.
- `let p: Percent = 101;` is an error at once.
- In arithmetic it is a normal number again, so `p + 10` is a `u8`.
- Inside of `part`, `p <= 100` is a fact that the compiler uses.

A refinement can have parameters. `Below<N>` is an index that always fits:

```rust
type Below<N: usize> = usize where self < N;

#[no_panic]
fn pick(a: &[u8; 16], i: Below<16>) -> u8 {
    a[i]
}

#[test]
fn below() {
    assert!(pick(&[7; 16], 3) == 7);
}
```

## Before and after a call

`pre` is the duty of the caller, and `post` the promise of the function. `result` is its result:

```rust
#[pre(b != 0)]
#[post(result <= a)]
fn div(a: u32, b: u32) -> u32 {
    a / b
}

#[no_panic]
fn rest(a: u32) -> u32 {
    a - div(a, 4)
}

#[test]
fn contracts() {
    assert!(rest(100) == 75);
}
```

- In `div`, `b != 0` is known, so the division has no check.
- In `rest`, `div(a, 4) <= a` is known, so the subtraction has none. The caller does not need to
  look into `div`.
- `div(1, 0)` is an error at once.

A condition can use the parameters, their fields and lengths, and functions that are `const` or
`pure`. Join several with `&&`, or write several attributes.

## Invariants

`inv` is what always holds for a struct:

```rust
#[inv(self.low <= self.high)]
struct Span {
    low: u32,
    high: u32,
}

impl Span {
    #[no_panic]
    fn size(&self) -> u32 {
        self.high - self.low
    }

    fn grow(&mut self, by: u32) {
        self.high += by;
    }
}

#[test]
fn spans() {
    let mut s = Span { low: 2, high: 5 };

    s.grow(2);

    assert!(s.size() == 5);
}
```

It is checked when a value is made, and after each assignment to a field that the condition reads.
So two such fields need an order in which it never breaks, or a new value:
`*s = Span { low, high };`. Such a field cannot be borrowed with `&mut`, because nobody could check
it then.

## No panics

`#[no_panic]` promises that the function cannot end the program. The compiler proves all conditions
in it, and of all functions that it calls:

```rust
#[no_panic]
fn middle(a: &[u8], low: usize, high: usize) -> u8 {
    if low < high && high <= a.len() {
        a[low + (high - low) / 2]
    } else {
        0
    }
}

#[no_panic]
fn sum(a: &[u32]) -> u64 {
    let mut n = 0u64;

    for x in a {
        n +%= *x as u64;
    }

    n
}

#[test]
fn proven() {
    assert!(middle(&[1, 2, 3], 0, 3) == 2 && sum(&[1, 2, 3]) == 6);
}
```

Without the `if`, the error is "nothing proves that an index out of bounds never happens here, which
`#[no_panic]` needs". To help the compiler:

- Test the condition with `if`, and say what happens else.
- Move it to the caller with `pre`, or into a type.
- Give a function that you call a `post`.
- Use `+%`, `-%` and `*%` where wrapping around is fine.

An `assert!` does not help: it is a check itself.

## What a failed check does

A check that fails writes its place and its reason to the output for errors, and ends the program
with `abort`. `panic!` and `assert!` can bring a reason, which is a text that is written there:

```rust
#[inline(never)]
fn half(n: u32) -> u32 {
    assert!(n % 2 == 0, "an odd number has no half");
    n / 2
}

#[test(panic)]
fn odd() {
    half(core::mem::keep(3));
}

#[test(panic)]
fn never_there() {
    panic!("nobody comes here");
}
```

A program can do something else instead, with one function that has `#[panic]`. It gets all of the
text, such as `src/main.em:5:12: an odd number has no half` and the end of the line:

```rust
#[panic]
fn stop(why: &str) {
    eprint!("sorry: ", why);
}

fn main() {
    println!("no check fails here");
}
```

- This is the way to write to a log, to blink a light or to restart a device without a system.
- The function may have the result `never`. If it returns, the program ends as before.
- A check that fails inside of it ends the program at once, so it cannot run twice.
- Without a library for C, nothing is written if there is no such function. The processor stops with
  an instruction for that.
- `lem test` does not use it: a test always ends in the same way.

## How a proof works

The compiler walks through the function and collects facts: branches that led to a place, checks
that did not fail, and conditions of parameters and calls. It then tries, from cheap to expensive:

1. the ranges of both sides: a `u8` is below 256;
2. chains of facts: `i < n` and `n <= a.len()`;
3. Z3, a solver, for conditions that somebody wrote, and for all in `#[no_panic]`.

Z3 has a limit that is counted in its own steps and not in time. So each computer gives the same
answer, and answers are kept in the [cache](../tool/cache.md).

Facts are about values that do not change. After a loop, only the condition of the loop and what
does not depend on it is known. Memory is followed from one statement to the next, so `self.len` is
the same until something can have written to it, such as a call.

`lem check -c` lists the checks that stay:

```sh
lem check -c src/main.em
```
