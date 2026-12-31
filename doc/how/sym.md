# Symbols

A _symbol_ is the name that a linker, a profiler or an object file sees. Those of Melo are short,
and have only letters, digits and `_`:

| In Melo                                  | Symbol                             |
| ---------------------------------------- | ---------------------------------- |
| `twice`                                  | `_M5twice`                         |
| `core::sort::quick<u32, [u32]::sort{0}>` | `_M4core4sort5quickIm_SmEB51KV0EE` |
| `drop alloc::vec::Vec<u8>`               | `_LJ5alloc3vec3VecIhE`             |

Each name has one symbol, and each symbol one name. There is no hash and no number of a build in it,
so the same source always gives the same symbols. `main` and functions with `#[expose]` or
`#[name("...")]` keep their name.

## Read them

`melo -d` copies a text, and writes the names in it as in Melo:

```sh
nm app | melo -d
perf script | melo -d
melo build -b asm -p /dev/stdout tool.me | melo -d
```

Debuggers do not need it, as `-g` tells them the names.

## How they are made

After `_M`, each part of the name has a short form:

| Form                 | Meaning                                                                        |
| -------------------- | ------------------------------------------------------------------------------ |
| `5twice`             | a word behind its length. `_` separates a word that begins with a digit or `_` |
| nothing              | `::` between two words                                                         |
| a small letter       | a type or a word of the language                                               |
| a capital letter     | a sign, or a bracket that opens                                                |
| `E`                  | the end of the last bracket                                                    |
| `V4`, `W4`, `A4`     | the numbers `4` and `-4`, and `; 4` in an array                                |
| `X2d`                | any other byte                                                                 |
| `B` and two digits   | what is there already: from which place on, and how long it is, less 4         |
| `C` and three digits | the same, with two digits for the place                                        |

Digits of `B` and `C` are `0-9a-zA-Z`. Places count from behind `_M`, as if nothing were left out.

| Letters       | Meaning                                                 |
| ------------- | ------------------------------------------------------- |
| `a s l x n i` | `i8 i16 i32 i64 i128 isize`                             |
| `h t m y o j` | `u8 u16 u32 u64 u128 usize`                             |
| `k f d p q`   | `f16 f32 f64 f80 f128`                                  |
| `b e u z v`   | `bool str () never Expr`                                |
| `g`           | `gen`                                                   |
| `R Q P O D`   | `&`, `&mut`, `*const`, `*mut`, `dyn`                    |
| `I S T K F Z` | `<`, `[`, `(`, `{`, `fn(`, `mut fn(`                    |
| `_ N Y M G U` | `, `, `::`, `->`, `/`, `of`, `as`                       |
| `J L H`       | `drop`, `next of`, `checked`: functions of the compiler |

What is no function has one more letter: `_M_s` is a static, `_M_t` a table for `dyn`, `_M_p` the
places of failed checks, and `_M_x` something that the compiler adds.
