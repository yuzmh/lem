# Macros

On this page: functions that run in the compiler and write code.

## Your first macro

A _macro_ takes pieces of a program as trees, and returns a new tree. It is written in Melo. Use one
when a function cannot do it, because it needs the expressions themselves.

```rust
macro square(x: Expr) -> Expr {
    quote { { let v = $x; v * v } }
}

#[test]
fn squares() {
    assert!(square!(10 + 2) == 144);
}
```

- `square!(...)` calls it. The arguments are trees, so `10 + 2` is not computed first.
- `quote { ... }` is a tree of the code inside.
- `$x` puts the tree `x` into it.
- The result takes the place of the call, and is checked like any code.

A tree is not text: `square!(10 + 2)` squares 12, and no parentheses are needed.

## Repeating a tree

`$x` copies the tree, so `x` runs as often as you put it in. Use `let` to compute once, as `square`
does.

```rust
macro thrice(x: Expr) -> Expr {
    let mut all = quote { 0 };

    for _ in 0..3 {
        all = quote { $all + $x };
    }

    all
}

#[test]
fn fifteen() {
    assert!(thrice!(5) == 15);
}
```

A macro is an ordinary function: it has variables and loops, and builds trees as values.

## Any number of arguments

A last parameter of the type `[Expr]` takes all remaining arguments. It has `len()` and indices.

```rust
macro largest(first: Expr, rest: [Expr]) -> Expr {
    let mut all = first;

    for i in 0..rest.len() {
        let next = rest[i];

        all = quote { { let a = $all; let b = $next; if a > b { a } else { b } } };
    }

    all
}

#[test]
fn many() {
    assert!(largest!(3, 9, 4) == 9);
}
```

## Types as arguments

```rust
macro zeros(t: Type, n: Expr) -> Expr {
    quote { [0 as $t; $n] }
}

#[test]
fn typed() {
    let a = zeros!(u16, 4);

    assert!(a.len() == 4 && a[3] == 0u16);
}
```

The macro gets the type as written. It cannot ask for its size or fields.

## Making items

A macro that returns `Items` stands between items, and can declare anything.

```rust
macro unit(name: Expr, of: Type) -> Items {
    quote {
        struct $name { value: $of }

        impl $name {
            fn new(value: $of) -> Self { Self { value } }
        }
    }
}

unit!(Meters, u32);

#[test]
fn meters() {
    assert!(Meters::new(3).value == 3);
}
```

`+` joins `Items`, so a loop can declare one item for each argument.

## Names do not clash

A variable of a macro and one of its caller are different, even with the same name. This is called
_hygiene_.

```rust
macro twice(x: Expr) -> Expr {
    quote { { let v = 2; v * $x } }
}

#[test]
fn apart() {
    let v = 10;

    assert!(twice!(v) == 20);
}
```

A name in a `quote` means what it means where the macro is; a name in an argument means what it
means where the call is. So a macro cannot reach a variable of the caller that it was not given.

## Errors

`error("text")` stops the macro, with an error at the call. Say what was expected.

```melo
macro one() -> Expr {
    error("give me something"); // error: give me something
    quote { 1 }
}

fn main() {
    println!("{}", one!());
}
```

An error in the code that a macro made shows the place inside `quote`, and a note "in this call of
the macro". `melo check -m file.me` prints the program after all macros.

## What macros cannot do

- **Trees, not types.** Macros run before types are known.
- **One item.** A derive sees only its own type.
- **No input.** No time and no environment, so the same call always gives the same tree. Files come
  in with [`embed!`](../ref/syntax.md) only.
- **An end.** At most 50 million steps and 64 MB per run, and 64 levels of macros in each other.
- **What is forbidden stays so.** Code from a macro obeys [`forbid(unsafe)`](unsafe.md) where it is
  called.

## Which to take

A [`const fn`](consts.md) computes a value, and a [generic function](generics.md) works for several
types. Both give better errors than a macro, so try them first. A macro is for leaving an argument
uncomputed, repeating code, or declaring items.

All trees and their functions are in the [reference](../ref/syntax.md#macros).

Next: [Derives](derives.md).
