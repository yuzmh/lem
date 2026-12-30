# The cask core

`core` is what each program has without a line in `cask.lem`. It is written in LEM, takes no memory,
and needs no library for C, but to print. The names in the first table need no `use`; your own names
win over them.

## Names without a use

| Names                                       | What they are                                                                             |
| ------------------------------------------- | ----------------------------------------------------------------------------------------- |
| `Option Result`                             | a [value that may be missing](structs.md#option-and-result), and one that may have failed |
| `Copy Clone Default Equal Order Hash Debug` | traits with [derives](structs.md#derives)                                                 |
| `Drop`                                      | the trait whose `drop` runs at the [end of a value](ownership.md#the-end-of-a-value)      |
| `Add Sub Mul Div Rem And Or Xor Shl Shr`    | traits for [operators](structs.md#operators), each with one such as `AddAssign` for `+=`  |
| `Neg Not Index IndexMut Deref DerefMut`     | traits for `-x`, `!x`, `a[i]` and `*x`                                                    |
| `Iter`                                      | the trait for [`for`](functions.md#values-for-loops)                                      |
| `Ordering`                                  | what `<=>` returns: `Less`, `Same` or `Greater`                                           |
| `Parse`, `Write`                            | what a text can become, and where one can go                                              |
| `print! println! eprint! eprintln!`         | write to the terminal, with a library for C                                               |
| `write! writeln!`                           | write to a `Write`                                                                        |
| `same! differ! dbg! todo! matches!`         | [tests](../tool/tests.md#comparing), and help while you write                             |
| `size_of align_of swap replace tag`         | about [memory](reference.md#native-functions)                                             |
| `slice_of slice_mut text_of`                | a slice or a text from a pointer or bytes                                                 |

## Texts and numbers

All that a macro such as `println!` gets is written one behind the other. A `Buffer<N>` holds a text
of up to `N` bytes on the stack:

```rust
use core::fmt::Buffer;

#[test]
fn written() {
    let mut to = Buffer::<64>::new();

    write!(&mut to, "x = ", 255, ", ", 0.1 + 0.2);
    same!(to.text(), "x = 255, 0.30000000000000004");
}
```

A float is written as the shortest text that reads back as the same number. A `Write` can also be a
[`String`](alloc.md#texts), or a type of your own.

```rust
#[test]
fn read() {
    same!("42".parse::<u8>(), Some(42));
    same!("300".parse::<u8>(), None);
    same!("2.5e3".parse::<f64>(), Some(2500.0));
    same!(u32::parse_base("ff", 16), Some(255));

    let mut words = "key = value".split(" = ");

    same!(words.next(), Some("key"));
    same!(words.next(), Some("value"));
    assert!("  a b ".trim() == "a b" && "abc".starts_with("ab"));
}
```

| Of a text     |                                                                               |
| ------------- | ----------------------------------------------------------------------------- |
| asks          | `len is_empty is_boundary contains starts_with ends_with find`                |
| gives a part  | `sub trim trim_start trim_end strip_prefix strip_suffix split_once`           |
| gives many    | `chars char_indices split lines words`, which are [generators](generators.md) |
| gives a value | `parse bytes`                                                                 |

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
| changes        | `fill copy_from swap reverse sort sort_by`                 |
| on sorted ones | `is_sorted search search_by`                               |

```rust
use core::iter;

#[test]
fn together() {
    let mut a = [3u32, 1, 2, 9];

    a.sort();
    assert!(a == [1, 2, 3, 9]);
    same!(a.search(&3), Ok(2));
    same!(a.find(&9), Some(3));

    let odd = iter::filter(&a, |x| **x % 2 == 1);

    same!(iter::sum(iter::map(odd, |x| *x * 10)), 130);
}
```

`sort` takes no memory, and elements that are equal may change places. `sort_by` takes the test for
"comes before".

## Modules

| Module       | What is in it                                                                       |
| ------------ | ----------------------------------------------------------------------------------- |
| `core::cmp`  | `min max`                                                                           |
| `core::iter` | `map filter fold sum count any all`                                                 |
| `core::mem`  | `take keep align_up`                                                                |
| `core::ptr`  | `null is_null copy drop_all`, for code with [`#[unsafe(mem)]`](effects.md#pointers) |
| `core::utf8` | `check decode encode`                                                               |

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
| `drop`            | a trait with one function | the end of a value                                                   |
| `copy`            | a trait without functions | values that are copied                                               |
| `gen`             | an enum like `Option`     | what the `next` of a generator returns                               |
| `try`             | an enum with two variants | [`?`](functions.md#errors)                                           |
| `bare`            | an enum                   | its variants need no path                                            |
| `tuple`           | a function                | what writes an `impl` for tuples                                     |
| `native`          | a function without a body | what the compiler does itself                                        |
| `panic`           | a function                | what a failed check calls                                            |
| `alloc`, `global` | a trait, a static         | [where memory comes from](alloc.md#your-own-allocator)               |
| `open`            | a trait                   | an `impl` can have other types in its functions                      |

This is the whole trait for `+`:

```text
#[op(add)]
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
