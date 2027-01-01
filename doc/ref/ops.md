# Operators

## Order

Those at the top bind the strongest. Operators of one row go from left to right.

| Operators             | Meaning                                      |
| --------------------- | -------------------------------------------- |
| `f(x) a.b a[i] x?`    | behind a value                               |
| `- ! * & &mut`        | before a value                               |
| `as`                  | conversion                                   |
| `* / % *%`            | products                                     |
| `+ - +% -%`           | sums                                         |
| `<< >>`               | shifts                                       |
| `&`                   | and, for bits                                |
| `^`                   | exclusive or                                 |
| `\|`                  | or                                           |
| `== != < <= > >= <=>` | comparisons, which do not follow one another |
| `&&`                  | and, for `bool`                              |
| `\|\|`                | or, for `bool`                               |
| `.. ..=`              | ranges                                       |
| `= += -=` ...         | assignments                                  |

## Meaning for native types

| Operator          | Meaning                                                          |
| ----------------- | ---------------------------------------------------------------- |
| `+ - *`           | an integer result that does not fit ends the program             |
| `/ %`             | rounds toward zero; dividing by zero ends the program            |
| `+% -% *%`        | the same, wrapping around                                        |
| `& \| ^ !`        | bits of integers, logic on `bool`                                |
| `<< >>`           | shifts; `>>` fills with the sign. Too many bits end the program. |
| `== != < <= > >=` | give a `bool`                                                    |
| `<=>`             | `Less`, `Same` or `Greater`                                      |
| `&& \|\|`         | the right side runs only if it matters                           |

## Traits for operators

| Trait                       | Operator               | Function                          |
| --------------------------- | ---------------------- | --------------------------------- |
| `Add Sub Mul Div Rem`       | `+ - * / %`            | `add sub mul div rem`             |
| `And Or Xor Shl Shr`        | `& \| ^ << >>`         | `and or xor shl shr`              |
| `AddAssign` ... `ShrAssign` | `+=` ... `>>=`         | `add_assign` ... `shr_assign`     |
| `AddWrap SubWrap MulWrap`   | `+% -% *%`             | `add_wrap sub_wrap mul_wrap`      |
| `Neg`, `Not`                | `-a`, `!a`             | `neg`, `not`                      |
| `Equal`                     | `== !=`                | `equal(&self, &Self) -> bool`     |
| `Order`                     | `< <= > >= <=>`        | `order(&self, &Self) -> Ordering` |
| `Index`, `IndexMut`         | `a[i]`, a change of it | `index`, `index_mut`              |
| `Deref`, `DerefMut`         | `*a`, a change of it   | `deref`, `deref_mut`              |

The other operand and the result can have any type. The index of `a[i]` is a `usize`. Without an
`AddAssign`, `a += b` is `a = a + b`.

`Copy`, `Iter` (`for`), `Drop` and `From` (`?`) are traits of the language too.
