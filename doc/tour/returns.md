# What functions return

On this page: references that leave a function, without writing lifetimes.

## The compiler reads the body

A function may return a reference into one of its parameters. The compiler reads the body to see
which one, and uses that at each call. You write no lifetimes.

```rust
fn longer(a: &str, b: &str) -> &str {
    if a.len() > b.len() { a } else { b }
}

#[test]
fn pick() {
    assert!(longer("lime", "lemon") == "lemon");
}
```

Since the result may be `a` or `b`, both stay borrowed while the result is used.

## Only what is returned

If only one parameter can be the result, only that one stays borrowed.

```rust
fn second(a: &u32, b: &u32) -> &u32 {
    b
}

#[test]
fn only_b() {
    let mut a = 1;
    let b = 2;
    let r = second(&a, &b);

    a = 3;

    assert!(*r == 2 && a == 3);
}
```

`a` can change while `r` lives, because `r` cannot point to it.

## The price

The body of a function is now part of its interface. If `second` returned `a` in some case, the line
`a = 3` above would become an error, at a place that did not change. Read such an error as: "the
function you call may borrow this now".

A function that calls itself, or a call through a [function value](closures.md) or a
[trait object](objects.md), may borrow from all parameters, since the compiler cannot look.

## Returning a local

A value that the function owns ends with the function, so it cannot be returned by reference.

```text
fn make() -> &u32 {
    let x = 5;

    &x
} // error: `x` cannot end here, because it is borrowed

fn main() {
    println!(*make());
}
```

Return the value itself instead.

## References in structs

A struct can hold references. The value then borrows what they point to, and the same rules apply.

```rust
struct Words {
    text: &str,
}

impl Words {
    fn size(&self) -> usize {
        self.text.len()
    }
}

#[test]
fn holds() {
    let w = Words { text: "one two" };

    assert!(w.size() == 7);
}
```

## References that a function stores

A function can also put a reference into something it has by `&mut`. The compiler sees that in the
body too.

```rust
struct Last {
    word: &u32,
}

fn keep(l: &mut Last, word: &u32) {
    l.word = word;
}

#[test]
fn stored() {
    let a = 1;
    let b = 2;
    let mut l = Last { word: &a };

    keep(&mut l, &b);

    assert!(*l.word == 2);
}
```

After the call, `l` borrows `b` too. So a list of references, `Vec<&T>`, needs nothing special:
`push` stores its parameter, and the list borrows it from then on.

```text
use alloc::Vec;

fn main() {
    let mut all = Vec::<&u32>::new();

    {
        let x = 1u32;

        all.push(&x);
    } // error: `x` cannot end here, because it is borrowed

    println!(all.len());
}
```

Next: [The end of a value](drop.md).
