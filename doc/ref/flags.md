# Flags

Flags have one letter. A value is the next argument, as in `-o max`. Those without a value can be
joined: `-gt`. `bench` has all flags of `test` but `-p`. `-h` behind a command explains it.

| Flag            | Commands                  | Meaning                                                  |
| --------------- | ------------------------- | -------------------------------------------------------- |
| `-k NAME`       | `build run check test`    | only this cask of the [workspace](../tool/work.md)       |
| `-o PROFILE`    | `build run test`          | `raw dev min max`: a [profile](../tool/prof.md)          |
| `-l LTO`        | `build run test`          | `none thin full`: [optimize across](../tool/prof.md#lto) |
| `-b KIND`       | `build`                   | [what to build](#what-to-build)                          |
| `-p PATH`       | `build`                   | where the result goes                                    |
| `-g`            | `build run test`          | [information for debuggers](../tool/debug.md#debuggers)  |
| `-d NAME=VALUE` | `build run check test`    | a value for [`#[when(...)]`](when.md)                    |
| `-n`            | `build run check test`    | without [`core`](../cask/owncore.md) and `std`           |
| `-j N`          | `build run check test`    | uses `N` threads, else all                               |
| `-x TARGET`     | `build run check test`    | the [target](../tool/target.md)                          |
| `-a CPU`        | `build run check test`    | the [processor](../tool/prof.md#the-processor)           |
| `-i LIST`       | `build run check test`    | features of the processor to use too                     |
| `-u LIST`       | `build run check test`    | features of the processor not to use                     |
| `-s KEY=VALUE`  | `build run check test`    | a [setting of the machine](machine.md)                   |
| `-r FOLDER`     | `build run test`          | where the libraries of the target are                    |
| `-e PROGRAM`    | `run test`                | what runs programs of the target                         |
| `-t`            | `build run check test`    | shows how long each step takes                           |
| `-w`            | `build run check test`    | makes errors of warnings                                 |
| `-q`            | those above, `add update` | says less                                                |

These belong to one command:

| Command      | Flag         | Meaning                                                     |
| ------------ | ------------ | ----------------------------------------------------------- |
| `add`        | `-n NAME`    | what the source calls it                                    |
| `add`        | `-t VERSION` | a tag, a branch or a commit                                 |
| `new`        | `-l`         | makes a library                                             |
| `new`        | `-w`         | makes a [workspace](../tool/work.md)                        |
| `test bench` | `-f TEXT`    | only those with `TEXT` in their name                        |
| `test`       | `-p`         | shows what good tests print, too                            |
| `check`      | `-c`         | shows the checks that stay for run time                     |
| `check`      | `-m`         | shows the [code of Melo](../tool/debug.md#look-at-the-code) |
| `check`      | `-p FILE`    | writes [why borrows are right](../how/proof.md)             |
| `update`     | `-l`         | only lists the casks that this one needs, and theirs        |

`list` shows what there is for `-x`, `-a`, `-i` and `-s`, such as `melo build -x list`. A flag wins
over `cask.melo`, and `cask.melo` over what a profile says.

With `check`, `-g` prints
[Markdown for public declarations](../tool/index.md#generating-documentation).

## What to build

| Kind      | Result                                                |
| --------- | ----------------------------------------------------- |
| `-b exe`  | a program; the default                                |
| `-b lib`  | an archive for other linkers                          |
| `-b dyn`  | a shared library                                      |
| `-b obj`  | an object file                                        |
| `-b asm`  | the machine code as text                              |
| `-b llvm` | the code for LLVM as text                             |
| `-b c`    | the whole program as [one file in C](../tool/c.md)    |
| `-b mir`  | the code of Melo between the source and LLVM, as text |

Libraries have the functions with [`#[expose]`](../tour/ffi.md#c-calls-melo).
