# The end of a value

On this page: when values end, and how your type can clean up when they do.

## Drop

A type that owns something outside itself implements the trait `Drop`. Its `drop` method runs when
a value of the type ends. That is how `Vec` and `Str` give their memory back.

```rust
struct Noisy;

impl Drop for Noisy {
    fn drop(&mut self) {
        println!("gone");
    }
}

fn main() {
    let a = Noisy;

    println!("working");
}
```

This prints `working` and then `gone`. You never call `drop` yourself.

## Order

Variables end at the end of their block, the last one first. A value that was never stored ends with
its statement. After a `let` it stays if the variable can refer to it, as in `let x = &make();`. One
that the condition of an `if` or `while` made ends before the block runs.

```rust
struct Noisy(u32);

impl Drop for Noisy {
    fn drop(&mut self) {
        println!("gone {self.0}");
    }
}

fn main() {
    let a = Noisy(1);
    let b = Noisy(2);

    Noisy(3);
    println!("working");
}
```

The output is `gone 3`, `working`, `gone 2`, `gone 1`.

## Ending early

To end a value before its block does, move it into a function or a smaller block.

```rust
struct Noisy(u32);

impl Drop for Noisy {
    fn drop(&mut self) {
        println!("gone {self.0}");
    }
}

fn consume(n: Noisy) {}

fn main() {
    let a = Noisy(1);

    consume(a);
    println!("after");
}
```

This prints `gone 1` first, then `after`.

## What does not run

A value that was moved away does not end where it was. When it may have been moved, Melo remembers
at run time whether to drop it. A new value for a variable ends the old one first. A program that
ends by a panic stops at once, and no `drop` runs.

A type with `Drop` cannot be [copied](moves.md#copies), and its fields cannot be moved out of it.

Next: [Generics](generics.md).
