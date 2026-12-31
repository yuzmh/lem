# Features

A scope turns parts of the language on or off with `#[enable(...)]`, `#[disable(...)]` and
`#[forbid(...)]`; see [the tour](../tour/features.md).

| Feature              | What needs it       | At first |
| -------------------- | ------------------- | -------- |
| `f16`, `f80`, `f128` | these types         | off      |
| `float`              | all floats          | on       |
| `generic`            | functions with `<>` | on       |
| `macro`              | calls of macros     | on       |

| Capability | What needs it            | At first |
| ---------- | ------------------------ | -------- |
| `mem`      | reading through pointers | on       |
| `ffi`      | calls of functions of C  | on       |
| `asm`      | assembly                 | on       |
| `unsafe`   | a name for these three   | on       |

A capability being on means that `#[unsafe(...)]` may allow it, not that code needs no
`#[unsafe(...)]`.

For a whole cask, `cask.lem` has the keys `enable`, `disable` and `forbid` under
[`[feat]`](cask.md).
