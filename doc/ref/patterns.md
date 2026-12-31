# Patterns

Patterns stand in `match`, `let`, `if let`, `while let`, `for` and parameters.

| Pattern                             | What fits                                          |
| ----------------------------------- | -------------------------------------------------- |
| `x`, `mut x`                        | everything, with a name                            |
| `_`                                 | everything, without a name                         |
| `x @ p`                             | what fits `p`, with a name                         |
| `5`, `-1`, `'a'`, `true`            | this value                                         |
| `"text"`                            | a `&str` with this text                            |
| `LIMIT`                             | the value of a constant                            |
| `1..5`, `1..=5`                     | a number from 1 to below 5, or up to 5             |
| `5..`, `..5`, `..=5`                | from 5 on, below 5, up to 5                        |
| `a \| b`                            | one of them; both bind the same names              |
| `[a, b]`                            | an array or slice with two elements                |
| `[a, .., b]`                        | at least two: the first and the last               |
| `[a, rest @ ..]`                    | the same, `rest` being a slice of the others       |
| `(a, b)`                            | a tuple                                            |
| `Point { x, y: 0 }`                 | a struct whose fields fit; `x` is short for `x: x` |
| `Point { x, .. }`                   | the same without the other fields                  |
| `Some(x)`, `Rect { w, h }`, `Empty` | a variant; `Shape::Empty` works too                |

- A name that is a variant or a constant means that one. Any other name is new.
- `if` behind a pattern of a `match` arm adds a condition; such an arm does not cover values.
- Behind a reference, the names are references.
- `if`, `while` and arms join patterns and conditions with `&&`.
- A pattern in `let` without `else` has to fit all values.
- A type with `Drop` cannot be taken apart.
