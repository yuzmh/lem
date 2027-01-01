# Words, literals and types

## Reserved words

```melo
as break const continue else enum extern false fn for if impl in let loop macro match mod mut pub
return static struct trait true type unsafe use where while yield
```

`dyn`, `each`, `quote`, `self`, `Self` and the native types have a meaning at certain places only.
All other names are free: a letter or `_`, then letters, digits and `_`.

Comments are `// ...` and `/* ... */`, which may nest.

## Literals

| Written as                             | Meaning                    |
| -------------------------------------- | -------------------------- |
| `42`, `1_000`, `0xff`, `0o17`, `0b101` | an integer                 |
| `42u8`, `0xffu32`                      | an integer with a type     |
| `1.5`, `2e10`, `1.5f32`, `1f32`        | a float                    |
| `'a'`, `'\n'`, `'\u{e9}'`              | the number of a character  |
| `b'a'`                                 | a byte, a `u8`             |
| `"text"`                               | a `&str`                   |
| `r"a\b"`, `r#"a "b""#`                 | a text without escapes     |
| `true`, `false`                        | a `bool`                   |
| `[1, 2, 3]`, `[0; 8]`                  | an array                   |
| `(1, true)`, `()`                      | a tuple, and the empty one |

Escapes: `\n \t \r \0 \\ \" \'`, `\x41` for a byte, `\u{e9}` for a character. A `\` at the end of a
line joins it with the next one, without the spaces that this begins with.

A number without a type takes the one its use asks for, and else is an `i32` or an `f64`.

## Types

| Type                               | Meaning                                                                    | Size in bytes   |
| ---------------------------------- | -------------------------------------------------------------------------- | --------------- |
| `u8` to `u128`, `i8` to `i128`     | integers                                                                   | 1 to 16         |
| `usize`, `isize`                   | integers as wide as an address                                             | 2, 4 or 8       |
| `f16`, `f32`, `f64`, `f80`, `f128` | floats                                                                     | 2, 4, 8, 16, 16 |
| `bool`                             | `true` or `false`                                                          | 1               |
| `()`, `never`                      | nothing, and what does not return                                          | 0               |
| `[T; N]`, `(T, U)`                 | an array, a tuple                                                          | of the parts    |
| `[T]`, `str`                       | elements in a row, text; behind a `&`                                      |                 |
| `&T`, `&mut T`                     | a reference                                                                | of a `usize`    |
| `&[T]`, `&str`, `&dyn Trait`       | a reference with a length or a table                                       | of two `usize`  |
| `&dyn fn(T) -> U`                  | the same for what can be called                                            | of two `usize`  |
| `&mut dyn mut fn(T) -> U`          | one that a call can change                                                 | of two `usize`  |
| `impl Trait`, `impl fn(T) -> U`    | a result whose type has no name, or a parameter of any type with the trait | of the type     |
| `*const T`, `*mut T`               | a pointer                                                                  | of a `usize`    |
| `fn(T, U) -> V`                    | a function                                                                 | of a `usize`    |

Types with names in lowercase are native. `f80` only exists on x86.

## Conversions

Only `as` changes the type of a value.

| From                 | To               | Result                                                          |
| -------------------- | ---------------- | --------------------------------------------------------------- |
| integer              | integer          | the lower bits; wider ones are filled with the sign, or zeros   |
| integer              | float            | the closest number                                              |
| float                | integer          | rounded to zero, the closest number of the type if out of range |
| float                | float            | the closest number                                              |
| `bool`               | integer          | 0 or 1                                                          |
| enum without values  | integer          | the number of the variant                                       |
| `&T`, `&[T]`, `&str` | pointer          | the address; `*const u8` for a text                             |
| pointer              | pointer, `usize` | the same address                                                |
| `usize`              | pointer          | the address                                                     |
