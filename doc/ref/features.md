# Features

A scope turns parts of the language on or off with `#[enable(...)]` and `#[forbid(...)]`; see
[the tour](../tour/features.md).

| Feature              | What needs it       | At first |
| -------------------- | ------------------- | -------- |
| `f16`, `f80`, `f128` | these types         | off      |
| `float`              | all floats          | on       |
| `generic`            | functions with `<>` | on       |
| `macro`              | calls of macros     | on       |
| `unsafe`             | `unsafe` code       | on       |

For a whole cask, `cask.melo` has the keys [`enable` and `forbid`](cask.md#keys).
