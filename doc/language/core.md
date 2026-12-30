# The cask core

`core` is what each program has without a line in `cask.lem`. It is written in LEM, takes no memory,
and only needs a library for C to print. The names in the first table need no `use`; your own names
win over them.

## Names without a use

| Names                                                           | What they are                                                                             |
| --------------------------------------------------------------- | ----------------------------------------------------------------------------------------- |
| `Option Result`                                                 | a [value that may be missing](structs.md#option-and-result), and one that may have failed |
| `Copy Clone Default Equal Order Hash Debug`                     | traits with [derives](structs.md#derives)                                                 |
| `Drop`                                                          | the trait whose `drop` runs at the [end of a value](ownership.md#the-end-of-a-value)      |
| `Add Sub Mul Div Rem And Or Xor Shl Shr Neg Not Index IndexMut` | traits for [operators](structs.md#operators)                                              |
| `Iter`                                                          | the trait for [`for`](functions.md#values-for-loops)                                      |
| `Ordering`                                                      | what `<=>` returns: `Less`, `Same` or `Greater`                                           |
| `Parse`, `Write`                                                | what a text can become, and where one can go                                              |
| `print! println! eprint! eprintln!`                             | write to the terminal                                                                     |
| `write! writeln!`                                               | write to a `Write`                                                                        |
| `same! differ! dbg! todo! matches!`                             | [tests](../tool/tests.md#comparing), and help while you write                             |
| `size_of align_of swap replace`                                 | about [memory](reference.md#native-functions)                                             |

## Texts and numbers

All that a macro such as `println!` gets is written one behind the other. Functions of numbers and
of `core::style` say how:

```rust
use core::fmt::Buffer;
use core::style::{right, zeros};

#[test]
fn written() {
    let mut to = Buffer::<64>::new();

    write!(
        &mut to,
        "x = ",
        255.hex(),
        ", ",
        3.14159.fixed(2),
        right("ab", 4),
        zeros(7, 3)
    );
    same!(to.text(), "x = ff, 3.14  ab007");
}
```

`Buffer<N>` holds a text of up to `N` bytes. A `Write` can also be the terminal, a
[`String`](alloc.md#texts), or a type of your own.

```rust
#[test]
fn read() {
    same!("42".parse::<u8>(), Some(42));
    same!("300".parse::<u8>(), None);
    same!("2.5e3".parse::<f64>(), Some(2500.0));

    let mut words = "key = value".split(" = ");

    same!(words.next(), Some("key"));
    same!(words.next(), Some("value"));
    assert!("  a b ".trim() == "a b" && "abc".startswith("ab"));
}
```

| Of a text     |                                                                              |
| ------------- | ---------------------------------------------------------------------------- |
| asks          | `len isempty contains startswith endswith find rfind equalfold`              |
| gives a part  | `sub trim trimstart trimend stripprefix stripsuffix splitonce`               |
| gives many    | `chars charindices split lines words`, which are [generators](generators.md) |
| gives a value | `parse bytes`                                                                |

| Of an integer      |                                                                                      |
| ------------------ | ------------------------------------------------------------------------------------ |
| compares           | `min max clamp abs signum absdiff iseven isodd`                                      |
| may fail           | `checkedadd checkedsub checkedmul checkeddiv checkedpow`, which return an `Option`   |
| stays in its range | `saturatingadd saturatingsub saturatingmul`                                          |
| bits               | `countones leadingzeros trailingzeros rotateleft rotateright swapbytes ispoweroftwo` |
| computes           | `pow isqrt ilog2 gcd divceil divfloor modfloor`                                      |
| of the type        | `u8::minvalue() u8::maxvalue()`                                                      |

| Of a float |                                                        |
| ---------- | ------------------------------------------------------ |
| compares   | `min max clamp abs copysign isnan isfinite totalorder` |
| rounds     | `floor ceil round trunc fract`                         |
| computes   | `sqrt`                                                 |

## Slices, order and loops

These are in modules, so they need their path or a `use`:

| Module        | What is in it                                                                               |
| ------------- | ------------------------------------------------------------------------------------------- |
| `core::slice` | `first last get chunks windows reversed contains find position fill reverse rotate splitat` |
| `core::sort`  | `sort sortby issorted search searchby`                                                      |
| `core::iter`  | `map filter fold sum count any all collect number take skip chain`                          |
| `core::mem`   | `take keep alignup`                                                                         |
| `core::ptr`   | `null isnull copy fill dropall`, for code with [`#[unsafe(mem)]`](effects.md#pointers)      |
| `core::utf8`  | `check decode encode`                                                                       |

```rust
use core::{iter, slice, sort};

#[test]
fn together() {
    let mut a = [3u32, 1, 2, 9];

    sort::sort(&mut a);
    assert!(a == [1, 2, 3, 9]);
    same!(sort::search(&a, &3), Ok(2));
    same!(slice::find(&a, &9), Some(3));

    let odd = iter::filter(&a, |x| **x % 2 == 1);

    same!(iter::sum(iter::map(odd, |x| *x * 10)), 130);
}
```

What `iter` returns is a generator, so nothing is computed before somebody asks for it, and no
memory is taken.

## A core of your own

The compiler knows no name of `core`. An attribute says what each declaration is for, so another
cask can take its place:

| Attribute         | On                        | What it is for                                                              |
| ----------------- | ------------------------- | --------------------------------------------------------------------------- |
| `op("+")`         | a trait with one function | an operator: `+ - * / % & \| ^ << >> == <=> -x !x a[i]`, `a[i] =` and `for` |
| `drop`            | a trait with one function | the end of a value                                                          |
| `copy`            | a trait without functions | values that are copied                                                      |
| `gen`             | an enum like `Option`     | what the `next` of a generator returns                                      |
| `try`             | an enum with two variants | [`?`](functions.md#errors)                                                  |
| `bare`            | an enum                   | its variants need no path                                                   |
| `tuple`           | a function                | what writes an `impl` for tuples                                            |
| `native`          | a function without a body | what the compiler does itself                                               |
| `panic`           | a function                | what a failed check calls                                                   |
| `alloc`, `global` | a trait, a static         | [where memory comes from](alloc.md#your-own-allocator)                      |
| `open`            | a trait                   | an `impl` can have other types in its functions                             |

This is the whole trait for `+`:

```text
#[op("+")]
#[open]
pub trait Add {
    fn add(self, other: Self) -> Self;
}
```

To change `core`, copy the folder `std/core` of LEM and name yours in `cask.lem`:

```text
[depend]
core = ../mine
```

`core = none`, or the flag `-n`, leaves it out. A program needs only the traits of what it uses
then: one that never writes `a + b` for its own types needs no `Add`.

## Where it is

`lem` looks for the standard casks in the folder `std` beside it, in `share/lem/std` of an
installation, and in `~/.lemlang/VERSION`. If they are nowhere, it reads them once from the Git
repository in the variable `LEM_STD`. `LEM_HOME` names another folder than `~/.lemlang`.
