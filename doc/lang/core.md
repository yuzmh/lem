# The cask core

`core` is what each program has without a line in `cask.lem`. It is written in LEM, takes no memory
and needs no library for C. The names in the first table need no `use`; your own names win over
them. On a system with a library for C, a program also has [`std`](std.md), with the terminal and
floats.

## Names without a use

| Names                                       | What they are                                                                            |
| ------------------------------------------- | ---------------------------------------------------------------------------------------- |
| `Option Result`                             | a [value that may be missing](struct.md#option-and-result), and one that may have failed |
| `Copy Clone Default Equal Order Hash Debug` | traits with [derives](struct.md#derives)                                                 |
| `Drop`                                      | the trait whose `drop` runs at the [end of a value](own.md#the-end-of-a-value)           |
| `Add Sub Mul Div Rem And Or Xor Shl Shr`    | traits for [operators](struct.md#operators), each with one such as `AddAssign` for `+=`  |
| `Neg Not Index IndexMut Deref DerefMut`     | traits for `-x`, `!x`, `a[i]` and `*x`                                                   |
| `From`                                      | the trait with which [`?`](fn.md#errors) makes another type of errors                    |
| `Iter`                                      | the trait for [`for`](fn.md#values-for-loops)                                            |
| `Ordering`                                  | what `<=>` returns: `Less`, `Same` or `Greater`                                          |
| `Parse`, `Write`                            | what a text can become, and where one can go                                             |
| `write! writeln!`                           | write to a `Write`                                                                       |
| `todo! matches!`                            | code that is not written yet, and whether a value fits a pattern                         |
| `swap replace`                              | about [memory](ref.md#functions-of-the-compiler)                                         |

## Texts and numbers

All that a macro such as `write!` gets is written one behind the other. A `Buf<N>` holds a text
of up to `N` bytes on the stack:

```rust
use core::fmt::Buf;

#[test]
fn written() {
    let mut to = Buf::<64>::new();

    write!(&mut to, "x = ", 255, ", ", true);
    same!(to.text(), "x = 255, true");
}
```

A `Write` gets texts, as `&str`. It can also be a [`Str`](alloc.md#texts), or a type of your own.
Floats are written and read by [`std`](std.md#floats).

```rust
#[test]
fn read() {
    same!("42".parse::<u8>(), Some(42));
    same!("300".parse::<u8>(), None);
    same!(u32::parse_base("ff", 16), Some(255));
    assert!("  a b ".trim() == "a b" && "abc".starts("ab"));
    same!("key=value".strip_start("key="), Some("value"));
    same!("a=b".cut("="), Some(("a", "b")));
}
```

| Of a text     |                                                      |
| ------------- | ---------------------------------------------------- |
| asks          | `len empty boundary has starts ends find`            |
| gives a part  | `sub trim trim_start trim_end strip_start strip_end` |
| gives many    | `split words chars indices`                          |
| gives a value | `cut parse bytes`                                    |

`split`, `words`, `chars` and `indices` are [generators](gen.md). `cut` gives what is before and
behind the first separator. [`std`](std.md#lines) adds `lines`.

| Of a byte |                                                |
| --------- | ---------------------------------------------- |
| asks      | `ascii digit alpha alnum lower upper space`    |
| changes   | `lc uc`, to lower and upper case               |
| reads     | `val(base)`, the value as a digit of this base |

## Numbers

```rust
#[test]
fn numbers() {
    same!(u8::MAX, 255);
    same!(200u8 +% 56, 0);
    same!(__add_over(200u8, 56), (0, true));
    same!(__add_sat(200u8, 56), 255);
    same!(40u32.next_pow2(), 64);
    same!(f64::PI.floor(), 3.0);
}
```

`+` ends the program if the result does not fit, [`+% -% *%`](ref.md#operators) wrap, and the
[functions of the compiler](ref.md#functions-of-the-compiler) tell or stop at the ends.

| Of an integer |                                 |
| ------------- | ------------------------------- |
| compares      | `min max clamp abs diff`        |
| bits          | `popcnt clz ctz rotl rotr`      |
| and           | `bswap bitrev`                  |
| computes      | `pow div_up log2`               |
| powers of two | `pow2 next_pow2`                |
| of the type   | `u8::MIN u8::MAX u8::BITS`      |

| Of an `f32` or `f64` |                                       |
| -------------------- | ------------------------------------- |
| compares             | `min max abs sign nan finite`         |
| rounds               | `floor ceil round trunc`              |
| computes             | `sqrt`                                |
| ends of the type     | `MIN MAX TINY EPS INF NAN`            |
| layout of the type   | `MANT EXP DIGITS`                     |
| numbers              | `PI TAU E LN2 LN10 LOG2E LOG10E SQRT2` |

The constants are those of the type, as `f32::PI`. `TINY` is the smallest number with all digits,
`EPS` what is between 1 and the next one, and `MANT` and `EXP` count the bits of the fraction and of
the exponent.

## Slices

Arrays, slices and all that derefs to a slice, such as a [`Vec`](alloc.md#lists), have these:

| What it does   | Functions                                                  |
| -------------- | ---------------------------------------------------------- |
| gives elements | `first last get get_mut min max`, which return an `Option` |
| searches       | `has find pos starts ends`                                 |
| gives parts    | `chunks windows split`                                     |
| changes        | `fill set swap rev`                                        |
| sorts          | `sort sort_by sorted`                                      |
| on sorted ones | `search search_by`                                         |

```rust
use core::iter;

#[test]
fn together() {
    let mut a = [3u32, 9, 1, 2];

    a.sort();
    same!(a.search(&3), Ok(2));
    same!(a.find(&9), Some(3));

    let odd = iter::filter(&a, |x| **x % 2 == 1);

    same!(iter::sum(iter::map(odd, |x| *x * 10)), 130);
    a.sort_by(|x, y| *x > *y);
    assert!(a == [9, 3, 2, 1]);
}
```

`sort` takes no memory, and elements that are equal may change places. `sort_by` takes the test for
"comes before".

## Modules

| Module       | What is in it                                                                      |
| ------------ | ---------------------------------------------------------------------------------- |
| `core::cmp`  | `min max`                                                                          |
| `core::iter` | `map filter fold sum count any all`                                                |
| `core::mem`  | `take keep align_up`                                                               |
| `core::ptr`  | `null null_mut drop_all`, for code with [`#[unsafe(mem)]`](effect.md#pointers) |
| `core::utf8` | `check decode encode`                                                              |

What `iter` returns is a generator, so nothing is computed before somebody asks for it, and no
memory is taken.

## A core of your own

The compiler knows no name of `core`. An attribute says what each declaration is for, so another
cask can take its place:

| Attribute         | On                        | What it is for                                                       |
| ----------------- | ------------------------- | -------------------------------------------------------------------- |
| `op(add)`         | a trait with one function | an operator: `add sub mul div rem and or xor shl shr eq cmp not neg` |
| `op(add_assign)`  | a trait with one function | `+=` and so on, for the ten of two values                            |
| `op(index)`       | a trait with one function | `a[i]`; also `index_mut`, `deref`, `deref_mut` and `next` for `for`  |
| `op(from)`        | a trait with one function | how `?` makes another type of errors                                 |
| `drop`            | a trait with one function | the end of a value                                                   |
| `copy`            | a trait without functions | values that are copied                                               |
| `range`           | a struct like `Range`     | what `a..b` is as a value                                            |
| `atomic`          | a struct with one field   | what several threads change                                          |
| `try`             | an enum with two variants | [`?`](fn.md#errors)                                                  |
| `bare`            | an enum                   | its variants need no path                                            |
| `tuple`           | a function                | what writes an `impl` for tuples                                     |
| `panic`           | a function                | what a failed check calls                                            |
| `alloc`, `global` | a trait, a static         | [where memory comes from](alloc.md#your-own-allocator)               |
| `open`            | a trait                   | an `impl` can have other types in its functions                      |

This is the whole trait for `+`:

```lem
#[op(add)]
#[open]
pub trait Add {
    fn add(self, other: Self) -> Self;
}
```

To change `core`, copy the folder `std/core` of LEM and name yours in `cask.lem`:

```ini
[dep]
core = ../mine
```

`core = none`, or the flag `-n`, leaves it out. A program needs only the traits of what it uses
then: one that never writes `a + b` for its own types needs no `Add`.

## Where it is

`lem` looks for the standard casks in the folder `std` beside it, in `share/lem/std` of an
installation, and in `~/.lemlang/VERSION`. If they are nowhere, it reads them once from the Git
repository in the variable `LEM_STD`. `LEM_HOME` names another folder than `~/.lemlang`.
