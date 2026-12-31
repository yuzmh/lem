# Ownership

A value has one _owner_: a variable, a field, or an element. It ends with its owner, at a place that
is known at compile time. So there is no collector, and no memory is freed twice or read after its
end.

## Moves

Giving a value to somebody else _moves_ it. The old owner has nothing then:

```lem
fn eat(b: Buffer) {}

fn again(b: Buffer) {
    eat(b);
    eat(b); // error: `b` has no value here
}
```

The compiler follows all ways through a function. A value that is gone on only one of them "may have
been moved before", which is an error too. A `mut` variable can get a new value after it was moved.

A field can be moved out of a variable. The others stay, and end with it, but the variable cannot be
used as a whole until the field has a new value:

```rust
use alloc::string::String;

struct Page {
    title: String,
    text: String,
}

fn title(p: Page) -> String {
    p.title
}

#[test]
fn moved() {
    let p = Page {
        title: String::from("LEM"),
        text: String::from("A language"),
    };

    assert!(title(p).len() == 3);
}
```

A value cannot be moved out of a reference, an element, or a type with `impl Drop`. Take an array
apart with a [pattern](match.md#taking-apart), or borrow the value.

## Copies

Numbers, `bool`, references `&T`, pointers and functions are _copied_ instead, and so are arrays and
tuples of them. Your own type is copied if it says so, and if all its parts can be:

```rust
#[derive(Copy)]
struct Point {
    x: i32,
    y: i32,
}

fn left(p: Point) -> i32 {
    p.x
}

#[test]
fn copies() {
    let p = Point { x: 1, y: 2 };

    assert!(left(p) + left(p) == 2);
}
```

`&mut T` is not copied, and neither is a type with `impl Drop`.

## The end of a value

A type with something to clean up has an `impl Drop`. Its function runs when the value ends:

```rust
struct Bell {
    count: *mut u32,
}

impl Drop for Bell {
    fn drop(&mut self) {
        #[unsafe(mem)]
        {
            *self.count += 1;
        }
    }
}

fn eat(b: Bell) {}

#[test]
fn ends() {
    let mut n = 0u32;

    {
        let a = Bell {
            count: &mut n as *mut u32,
        };
        let b = Bell {
            count: &mut n as *mut u32,
        };

        eat(a);
        assert!(n == 1);
    }

    assert!(n == 2);
}
```

- Variables end with their block, the last one first. Then the fields of a struct end.
- A value without a variable, such as the result of `f();`, ends with its statement.
- What was moved away does not end here, and what may have been moved is tracked by a flag.
- A new value for a variable ends the old one first.
- Nobody calls `drop`. To end a value early, move it into a function or a block.

## References

`&x` borrows a value to read it, and `&mut x` to change it. The rules:

1. A value can be borrowed by many `&`, or by one `&mut`.
2. While it is borrowed, nobody else changes, moves or ends it. After `&mut`, nobody else reads it.
3. A borrow lasts until its reference is used for the last time, and not until the end of the block.

```rust
fn grow(n: &mut u32) {
    *n += 1;
}

#[test]
fn borrows() {
    let mut x = 1u32;
    let r = &x;
    let s = &x;

    assert!(*r + *s == 2);

    grow(&mut x);
    assert!(x == 2);
}
```

`*r` is the value behind a reference. Fields, functions and indices find it without a `*`.

What breaks the rules is an error, with the place where it was borrowed:

```lem
fn dangling() {
    let r;

    {
        let x = 5u32;

        r = &x;
    } // error: `x` cannot end here, because it is borrowed

    assert!(*r == 5);
}
```

Two fields of a struct can be borrowed apart. Elements of an array cannot, as an index is only known
at run time; `split_at_mut` divides a slice in two.

## Functions

A reference that a function returns points into one of its parameters. The compiler reads the body
to find out which, and tells the callers:

```rust
fn second(a: &u32, b: &u32) -> &u32 {
    b
}

#[test]
fn inferred() {
    let mut a = 1u32;
    let b = 2u32;
    let r = second(&a, &b);

    a = 3; // only `b` can be in the result

    assert!(*r == 2 && a == 3);
}
```

So nobody writes lifetimes. The price is that the body is a part of the interface: if `second`
returned `a` in some case, `a = 3` would become an error here. In a function that calls itself, the
result may borrow from all parameters. The same holds for a call through a function value or a trait
object, whose body nobody knows.

## References in structs

A struct can have references. The value borrows then what they point to:

```rust
struct Words {
    text: &[u8],
    at: usize,
}

impl Words {
    fn first(&self) -> &u8 {
        &self.text[self.at]
    }
}

#[test]
fn holds() {
    let bytes = [7u8, 8, 9];
    let w = Words {
        text: &bytes,
        at: 1,
    };

    assert!(*w.first() == 8);
}
```

## References in containers

A function may also store a reference into something that it has with `&mut`. The compiler finds
this in its body, as it does for results:

```rust
struct Last {
    word: &u32,
}

fn keep(l: &mut Last, word: &u32) {
    l.word = word;
}

#[test]
fn stored() {
    let (a, b) = (1u32, 2u32);
    let mut l = Last { word: &a };

    keep(&mut l, &b);

    assert!(*l.word == 2);
}
```

After the call, `l` borrows `b` as well as `a`. So a list of references such as
[`Vec<&T>`](alloc.md#lists) needs nothing special: `push` stores its parameter, and the list borrows
it from then on.
