# cask.lem

How the file is written is on the page of [casks](../tool/cask.md). These are all sections and keys.
An unknown one is an error.

## Sections and keys

| Section          | Key                           | Meaning                                                       | Without it            |
| ---------------- | ----------------------------- | ------------------------------------------------------------- | --------------------- |
| `[cask]`         | `name`                        | small letters, digits and `_`                                 | an error              |
|                  | `late`                        | files in `src` that other casks only read when they name them |                       |
|                  | `version`                     | the version of the cask, or `work`                            | `0.0.0`               |
| `[build]`        | `profile`                     | the profile of `run` and `test`                               | `dev`                 |
|                  | `target`                      | the [target](../tool/target.md) to build for                  | this computer         |
|                  | `link`                        | libraries of C                                                | only that of C itself |
| `[dep]`          | any name                      | a [dependency](../tool/dep.md)                                |                       |
| `[feat]`         | `enable`, `disable`, `forbid` | [features](features.md), for all files                        |                       |
| `[profile NAME]` | see below                     |                                                               |                       |
| `[target NAME]`  | see below                     |                                                               |                       |
| `[work]`         | `casks`                       | folders or patterns of the [casks](../tool/work.md)           |                       |
|                  | `version`                     | what `version = work` takes                                   |                       |

## Profiles and targets

`NAME` of a profile is `raw`, `dev`, `min` or `max`.

| Section          | Keys                                                                     |
| ---------------- | ------------------------------------------------------------------------ |
| `[profile NAME]` | `lto` (`none thin full`), `debug` (`yes no`), and [settings](machine.md) |
| `[target NAME]`  | `root`, `run`, and [settings](machine.md)                                |

`root` is the folder with the libraries of the target, as `-r`; `run` is what runs its programs, as
`-e`.

```ini
[build]
target = linux/aarch64

[profile max]
cpu = x86-64-v3

[target linux/aarch64]
cpu = cortex-a72
with = crc,aes
root = /usr/aarch64-linux-gnu
run = qemu-aarch64
```
