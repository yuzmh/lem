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
| `size_of align_of swap replace tag`         | about [memory](ref.md#native-functions)                                                  |
| `slice_of slice_mut text_of`                | a slice or a text from a pointer or bytes                                                |

## Texts and numbers

All that a macro such as `write!` gets is written one behind the other. A `Buffer<N>` holds a text
of up to `N` bytes on the stack:

```rust
use core::fmt::Buffer;

#[test]
fn written() {
    let mut to = Buffer::<64>::new();

    write!(&mut to, "x = ", 255, ", ", true);
    same!(to.text(), "x = 255, true");
}
```

A `Write` can also be a [`String`](alloc.md#texts), or a type of your own. Floats are written and
read by [`std`](std.md#floats).

```rust
#[test]
fn read() {
    same!("42".parse::<u8>(), Some(42));
    same!("300".parse::<u8>(), None);
    same!(u32::parse_base("ff", 16), Some(255));
    assert!("  a b ".trim() == "a b" && "abc".starts_with("ab"));
    same!("key=value".strip_prefix("key="), Some("value"));
}
```

| Of a text     |                                                                        |
| ------------- | ---------------------------------------------------------------------- |
| asks          | `len is_empty is_boundary contains starts_with ends_with find`         |
| gives a part  | `sub trim trim_start trim_end strip_prefix strip_suffix`               |
| gives many    | `chars char_indices`, which are [generators](gen.md)                   |
| gives a value | `parse bytes`                                                          |

| Of a byte |                                                                                   |
| --------- | --------------------------------------------------------------------------------- |
| asks      | `is_ascii is_digit is_alphabetic is_alphanumeric is_lower is_upper is_whitespace` |
| changes   | `to_lower to_upper to_digit`                                                      |

| Of an integer      |                                                                               |
| ------------------ | ----------------------------------------------------------------------------- |
| compares           | `min max clamp abs abs_diff`                                                  |
| may fail           | `checked_add checked_sub checked_mul checked_div checked_rem checked_pow`     |
| stays in its range | `saturating_add saturating_sub saturating_mul`                                |
| wraps and tells    | `overflowing_add overflowing_sub overflowing_mul`                             |
| bits               | `count_ones leading_zeros trailing_zeros rotate_left rotate_right swap_bytes` |
| computes           | `pow ilog2 div_ceil is_power_of_two next_power_of_two`                        |
| of the type        | `u8::min_value() u8::max_value()`                                             |

| Of a float  |                                            |
| ----------- | ------------------------------------------ |
| compares    | `min max abs copysign is_nan is_finite`    |
| rounds      | `floor ceil round trunc`                   |
| computes    | `sqrt`                                     |
| of the type | `infinity() nan() max_value() min_value()` |

`core::num` also has `PI` and `E`.

## Slices

Arrays, slices and all that derefs to a slice, such as a [`Vec`](alloc.md#lists), have these:

| What it does   | Functions                                                  |
| -------------- | ---------------------------------------------------------- |
| gives elements | `first last get get_mut min max`, which return an `Option` |
| searches       | `contains find position starts_with ends_with`             |
| gives parts    | `chunks windows split_at_mut`                              |
| changes        | `fill copy_from swap reverse`                              |
| on sorted ones | `search search_by`                                         |

```rust
use core::iter;

#[test]
fn together() {
    let a = [1u32, 2, 3, 9];

    same!(a.search(&3), Ok(2));
    same!(a.find(&9), Some(3));

    let odd = iter::filter(&a, |x| **x % 2 == 1);

    same!(iter::sum(iter::map(odd, |x| *x * 10)), 130);
}
```

[Sorting](std.md#sorting) is in `std`.

## Modules

| Module       | What is in it                                                                      |
| ------------ | ---------------------------------------------------------------------------------- |
| `core::cmp`  | `min max`                                                                          |
| `core::iter` | `map filter fold sum count any all`                                                |
| `core::mem`  | `take keep align_up`                                                               |
| `core::ptr`  | `null is_null copy drop_all`, for code with [`#[unsafe(mem)]`](effect.md#pointers) |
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
| `gen`             | an enum like `Option`     | what the `next` of a generator returns                               |
| `try`             | an enum with two variants | [`?`](fn.md#errors)                                                  |
| `bare`            | an enum                   | its variants need no path                                            |
| `tuple`           | a function                | what writes an `impl` for tuples                                     |
| `native`          | a function without a body | what the compiler does itself                                        |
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
