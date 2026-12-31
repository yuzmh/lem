# The command

`lem` is one command for all work on a program. Its first argument says what to do:

| Command                 | What it does                                                          |
| ----------------------- | --------------------------------------------------------------------- |
| `lem new PATH`          | makes a [cask](cask.md) in a new folder, or in this one with `.`      |
| `lem build [FILE]`, `b` | builds the cask, or one file                                          |
| `lem run [FILE]`, `r`   | builds and runs it. Arguments for the program follow `--`.            |
| `lem check [FILE]`, `c` | only looks for errors                                                 |
| `lem test [FILE]`, `t`  | runs the [tests](test.md)                                             |
| `lem bench [FILE]`      | runs the [measurements](test.md#measurements)                         |
| `lem add PLACE`, `a`    | adds a [dependency](cask.md#dependencies) to `cask.lem`               |
| `lem prune`, `p`        | removes what [no program needs](cache.md#make-it-smaller) any more    |
| `lem clean`             | removes what `lem` has made                                           |
| `lem update`, `u`       | renews the exact versions of the [dependencies](cask.md#dependencies) |

`lem -h` lists them, `lem build -h` explains one, and `lem -v` tells the version. `lem -d` reads the
[symbols](../how/sym.md) in a text.

```sh
lem r
lem t -f parse
lem b -o max
lem run tool.em -- first second
```

A single file needs no cask. It is a program with its own `main`, and can use the files next to it
as [modules](../lang/mod.md).

## Flags

Flags have one letter. A value is the next argument, as in `-o max`. Those without a value can be
joined: `-gt`. `bench` has all flags of `test` but `-p`.

| Flag            | Commands                   | Meaning                                                                  |
| --------------- | -------------------------- | ------------------------------------------------------------------------ |
| `-k NAME`       | `build run check test`     | only this cask of the [workspace](cask.md#workspaces)                    |
| `-o PROFILE`    | `build run test`           | how much to optimize: a [profile](prof.md)                               |
| `-l LTO`        | `build run test`           | whether to [optimize across the program](prof.md#lto)                    |
| `-b KIND`       | `build`                    | [what to build](#what-to-build)                                          |
| `-p PATH`       | `build`                    | where the result goes                                                    |
| `-g`            | `build run test`           | adds [information for debuggers](debug.md#debuggers)                     |
| `-d NAME=VALUE` | `build run check test`     | a value for [`#[when(...)]`](../lang/attr.md#when)                       |
| `-n`            | `build run check test`     | without [`core`](../lang/core.md#a-core-of-your-own)                     |
| `-j N`          | `build run check test`     | uses `N` threads, and else all                                           |
| `-x TARGET`     | `build run check test`     | the [target](target.md) to build for                                     |
| `-a CPU`        | `build run check test`     | the [processor](prof.md#the-processor): `native`, `x86-64-v3`, and so on |
| `-i`, `-u LIST` | `build run check test`     | [features](target.md#processors-and-features) to use too, and not to use |
| `-s KEY=VALUE`  | `build run check test`     | any other [setting of the machine](target.md#settings-of-the-machine)    |
| `-r FOLDER`     | `build run test`           | where the libraries of the target are                                    |
| `-e PROGRAM`    | `run test`                 | what runs programs of the target                                         |
| `-t`            | `build run check test`     | shows how long each step takes                                           |
| `-w`            | `build run check test`     | makes errors of warnings                                                 |
| `-q`            | all of these, `add update` | says less                                                                |

These belong to one command:

| Command      | Flag         | Meaning                                              |
| ------------ | ------------ | ---------------------------------------------------- |
| `add`        | `-n NAME`    | what the source calls it                             |
|              | `-t VERSION` | a tag, a branch or a commit                          |
| `new`        | `-l`         | makes a library                                      |
| `new`        | `-w`         | makes a [workspace](cask.md#workspaces)              |
| `test bench` | `-f TEXT`    | only those with `TEXT` in their name                 |
| `test`       | `-p`         | shows what good tests print, too                     |
| `check`      | `-c`         | shows the checks that stay for run time              |
| `check`      | `-m`         | shows the [code of LEM](debug.md#look-at-the-code)   |
| `update`     | `-l`         | only lists the casks that this one needs, and theirs |

`list` shows what there is for `-x`, `-a`, `-i` and `-s`, such as `lem build -x list`.

A flag wins over `cask.lem`, and `cask.lem` over what a profile says.

## What to build

| Kind      | Result                                               |
| --------- | ---------------------------------------------------- |
| `-b exe`  | a program. This is the default.                      |
| `-b lib`  | an archive for other linkers                         |
| `-b dyn`  | a shared library                                     |
| `-b obj`  | an object file                                       |
| `-b asm`  | the machine code as text                             |
| `-b llvm` | the code for LLVM as text                            |
| `-b mir`  | the code of LEM between the source and LLVM, as text |

The last three are for [looking inside](debug.md#look-at-the-code). Libraries have the functions
with [`#[expose]`](../lang/ffi.md#from-c).

## Errors

An error shows the place and its line. A note under it shows another place that belongs to it:

```text
src/main.em:5:5: error: `x` cannot change, because it is borrowed
    5 |     x = 2;
      |     ^
```

There is at most one error for each function, so that none follows from another. `lem` ends with 0
if all went well, and with 1 after an error or a failed test. `lem run` ends as the program does.
