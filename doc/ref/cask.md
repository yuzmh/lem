# cask.melo

How the file is written is on the page of [casks](../tool/cask.md). These are all keys and sections.
An unknown one is an error.

## Keys

They stand at the top, before all sections.

| Key       | Meaning                                                                                    | Without it            |
| --------- | ------------------------------------------------------------------------------------------ | --------------------- |
| `name`    | small letters, digits and `_`                                                              | an error              |
| `version` | the version, or `work` for that of the workspace                                           | `0.0.0`               |
| `link`    | libraries of C                                                                             | only that of C itself |
| `profile` | the profile of `run` and `test`                                                            | `dev`                 |
| `target`  | the [target](../tool/target.md) to build for                                               | this computer         |
| `forbid`  | what its code must [not do](../tour/features.md): `unsafe asm float alloc panic recursion` |                       |
| `enable`  | types that are not everywhere: `f16 f80 f128`                                              |                       |
| `late`    | files in `src` that other casks only read when they name them                              |                       |
| `casks`   | the folders of a [workspace](../tool/work.md), or patterns; it needs no `name`             |                       |

## Sections

| Section                             | Keys                                                                     |
| ----------------------------------- | ------------------------------------------------------------------------ |
| `[dep]`                             | any name, for a [dependency](../tool/dep.md)                             |
| `[bin]`                             | the name of a [program](../tool/cask.md#several-programs), and its file  |
| `[raw]` `[dev]` `[min]` `[max]`     | `lto` (`none thin full`), `debug` (`yes no`), and [settings](machine.md) |
| `[linux/aarch64]` or another target | `root`, `run`, and [settings](machine.md)                                |

`root` is the folder with the libraries of the target, as `-r`; `run` is what runs its programs, as
`-e`.

```ini
name = app
target = linux/aarch64

[max]
cpu = x86-64-v3

[linux/aarch64]
cpu = cortex-a72
with = crc,aes
root = /usr/aarch64-linux-gnu
run = qemu-aarch64
```
