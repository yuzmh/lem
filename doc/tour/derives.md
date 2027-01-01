# Derives and attributes

On this page: macros that write an `impl` from the fields of a type.

## Derives of core

`#[derive(...)]` before a type writes the `impl`s for you.

| Derive    | What the type gets                                   |
| --------- | ---------------------------------------------------- |
| `Copy`    | values are [copied](moves.md#copies), not moved      |
| `Clone`   | `clone()`                                            |
| `Equal`   | `==` and `!=`                                        |
| `Order`   | `<`, `<=`, `>`, `>=` and `<=>`, field by field       |
| `Default` | a value to start with, made from those of the fields |
| `Hash`    | a number for hash tables                             |
| `Debug`   | printing                                             |

```rust
#[derive(Debug, Equal, Default)]
struct Point {
    x: i32,
    y: i32,
}

#[test]
fn derived() {
    let p = Point::default();

    assert!(p == Point { x: 0, y: 0 });
    same!(p, Point { x: 0, y: 0 });
}
```

`same!` needs `Equal` and `Debug`: it prints both sides when they differ. `Copy` is known to the
compiler; the others are macros in `core`. A derive for a type with parameters works for each
choice whose types have the trait.

An enum says with `#[default]` which of its variants is the one to start with:

```rust
#[derive(Default, Equal)]
enum Level {
    Low,
    #[default]
    Middle,
    High,
}

#[test]
fn started() {
    assert!(Level::default() == Level::Middle);
}
```

## Your own derive

A derive is a macro that takes the whole type and returns items to add to it. It takes an `Item`,
and can ask what the item has.

```rust
trait Count {
    fn count() -> u32;
}

macro Count(item: Item) -> Items {
    let name = ident(item.name());
    let n = number(item.count());

    quote {
        impl Count for $name {
            fn count() -> u32 { $n }
        }
    }
}

#[derive(Count)]
struct Point {
    x: i32,
    y: i32,
}

#[test]
fn counted() {
    assert!(Point::count() == 2);
}
```

`item.name()` is the name as a text, and `ident` makes a name of a text again. `number(n)` makes a
number of the program. A longer derive is in the [cookbook](../cook/encode.md).

## Looking at a type

| Call            | Result                                                    |
| --------------- | --------------------------------------------------------- |
| `item.name()`   | its name, as a text                                       |
| `item.isenum()` | whether it is an enum                                     |
| `item.count()`  | the number of fields, or of variants                      |
| `item.field(i)` | field or variant number `i`                               |
| `f.name()`      | the name of a field or variant; a number for unnamed ones |
| `f.type()`      | the type of a field                                       |
| `f.count()`     | the number of values of a variant, and 0 for a field      |
| `f.field(i)`    | value number `i` of a variant                             |
| `f.has("a")`    | whether the item, field or variant has the attribute `a`  |

`text(s)` makes a text of the program, where `ident(s)` makes a name: with `f.name()` being `side`,
`self.${ident(f.name())}` reads the field, and `${text(f.name())}` is `"side"`.

## Attribute macros

`#[name]` calls the macro `name` with the item behind it. The result replaces the item, so put
`$item` into it to keep it.

```rust
macro counted(item: Item) -> Items {
    let name = ident(item.name());
    let n = number(item.count());

    quote {
        $item

        impl $name { const fn fields() -> usize { $n } }
    }
}

#[counted]
struct Point {
    x: i32,
    y: i32,
}

#[test]
fn fields() {
    assert!(Point::fields() == 2);
}
```

Such an attribute takes no arguments, and cannot have the name of a [built-in
attribute](../ref/attr.md).

Next: [Layout in memory](layout.md).
