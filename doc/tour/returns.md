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

## Declared sources

Use `#[borrow(a, b)]` to say which parameters the result may borrow from. At a call both stay
borrowed while the result is in use, even if the body currently returns only `a`. Returning a
reference from a third parameter is an error in the function itself.

```rust
#[borrow(a, b)]
pub fn select(a: &i32, b: &i32, cond: bool) -> &i32 {
    if cond {
        return a;
    }

    return b;
}

#[test]
fn either() {
    assert!(*select(&1, &2, true) == 1);
    assert!(*select(&1, &2, false) == 2);
}
```

Name each source once. The attribute describes the result. The compiler still checks local
references and infers what the function stores through a mutable reference.

## The price

Without the attribute the body is part of the interface.
If `second` returned `a` in some case, the line
`a = 3` above would become an error, at a place that did not change. Read such an error as: "the
function you call may borrow this now".

Without `borrow`, a body that is not written yet tells nothing.
So with `todo!()` in it, the result borrows all
parameters that it could, and the callers stay right when you write the rest:

```melo
fn pick(a: &str, b: &str) -> &str {
    todo!()
}

fn main() {
    let mut a = alloc::Str::from("lime");
    let r = pick(&a, "lemon");

    a += "s"; // error: `a` cannot change, because it is borrowed
    println!("{r}");
}
```

`panic!()` does not do that: it says that the function never returns.

## Traits

With `T: Trait`, the compiler checks a function again for each type that it is used with. What
counts is the body in the `impl` of that type, as in any other call:

```melo
trait Name {
    fn name(&self, other: &str) -> &str;
}

struct Own {
    text: &str,
}

impl Name for Own {
    fn name(&self, other: &str) -> &str {
        self.text
    }
}

struct Other;

impl Name for Other {
    fn name(&self, other: &str) -> &str {
        other
    }
}

fn show<T: Name>(x: &T) {
    let mut a = alloc::Str::from("lime");
    let r = x.name(&a);

    a += "s"; // error: `a` cannot change, because it is borrowed
    println!("{r}");
}

fn main() {
    show(&Own { text: "lemon" });
    show(&Other);
}
```

`show` is right for `Own`, whose `name` never returns `other`. It is wrong for `Other`, and without
the last line, this would compile. So another `impl` can make a generic function wrong that did not
change. The error is in the function, and not at the call.

With `&dyn Trait`, nobody knows the `impl` at the call. The compiler takes this for granted:

- The result can borrow from all parameters, and from the object.
- A function with `&mut self` can keep each reference that it gets. So what you give it has to live
  as long as the object.
- A function with `&self` keeps none in the object. An `impl` that does, such as in a `Lock`, cannot
  be a `dyn Trait`, which is an error where you make one.

The same holds for `&dyn fn` and `&mut dyn mut fn`. A call of a plain [function
value](closures.md) can also return and store what it gets. For an immutable local assigned a
single named function whose address as a local is never taken, the compiler uses that function's
borrow information.

## Returning a local

A value that the function owns ends with the function, so it cannot be returned by reference.

```melo
fn make() -> &u32 {
    let x = 5;

    &x
} // error: `x` cannot end here, because it is borrowed

fn main() {
    println!("{}", *make());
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

```melo
use alloc::Vec;

fn main() {
    let mut all = Vec::<&u32>::new();

    {
        let x = 1u32;

        all.push(&x);
    } // error: `x` cannot end here, because it is borrowed

    println!("{}", all.len());
}
```

Next: [The end of a value](drop.md).
