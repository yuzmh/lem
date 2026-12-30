# The command

`lem` is one command for all work on a program. Its first argument says what to do:

| Command                 | What it does                                                          |
| ----------------------- | --------------------------------------------------------------------- |
| `lem new NAME`          | makes a [cask](cask.md) in a new folder                               |
| `lem init`              | makes one in this folder                                              |
| `lem build [FILE]`      | builds the cask, or one file                                          |
| `lem run [FILE]`        | builds and runs it. Arguments for the program follow `--`.            |
| `lem check [FILE]`      | only looks for errors                                                 |
| `lem test [FILE]`       | runs the [tests](test.md)                                             |
| `lem bench [FILE]`      | runs the [measurements](test.md#measurements)                         |
| `lem clean`             | removes what `lem` has made                                           |
| `lem update`            | renews the exact versions of the [dependencies](cask.md#dependencies) |
| `lem tree`              | shows the dependencies, and theirs                                    |
| `lem targets [TEXT]`    | lists what programs can be [built for](target.md)                     |
| `lem cpus [TARGET]`     | lists the processors of a target                                      |
| `lem features [TARGET]` | lists what these can have, and marks what is used                     |
| `lem version`           | the version of `lem`                                                  |
| `lem help [COMMAND]`    | all commands, or the flags of one                                     |

The first letters are enough where only one command begins with them. `b`, `c`, `r` and `t` are
`build`, `check`, `run` and `test`:

```sh
lem r
lem t -f parse
lem b -o:max
lem run tool.em -- first second
```

A single file needs no cask. It is a program with its own `main`, and can use the files next to it
as [modules](../lang/mod.md).

## Flags

Flags have one letter. Those with a choice take it behind a colon, and those with a value take it as
the next argument.

| Flag                            | Meaning                                                                  |
| ------------------------------- | ------------------------------------------------------------------------ |
| `-o:PROFILE`                    | how much to optimize: a [profile](prof.md)                               |
| `-l:none`, `-l:thin`, `-l:full` | whether to [optimize across the program](prof.md#lto)                    |
| `-a CPU`                        | the [processor](prof.md#the-processor): `native`, `x86-64-v3`, and so on |
| `-i LIST`, `-u LIST`            | [features](target.md#processors-and-features) to use too, and not to use |
| `-s:KEY=VALUE`                  | any other [setting of the machine](target.md#settings-of-the-machine)    |
| `-x TARGET`                     | the [target](target.md) to build for                                     |
| `-r FOLDER`                     | where the libraries of the target are                                    |
| `-e PROGRAM`                    | what runs programs of the target                                         |
| `-b:KIND`                       | [what to build](#what-to-build)                                          |
| `-p PATH`                       | where the result goes                                                    |
| `-d:NAME=VALUE`                 | a value for [`#[when(...)]`](../lang/attr.md#when)                       |
| `-g`                            | adds [information for debuggers](debug.md#debuggers)                     |
| `-n`                            | without [`core`](../lang/core.md#a-core-of-your-own)                     |
| `-f TEXT`                       | only tests and measurements with `TEXT` in their name                    |
| `-j N`                          | uses `N` threads, and else all                                           |
| `-c`                            | shows the checks that stay for run time                                  |
| `-t`                            | shows how long each step takes                                           |
| `-w`                            | makes errors of warnings                                                 |
| `-v`, `-q`                      | says more, or less                                                       |
| `-l`, `-w`                      | with `new` and `init`: makes a library, or a workspace                   |
| `-k NAME`                       | only this cask of the [workspace](cask.md#workspaces)                    |

A flag wins over `cask.lem`, and `cask.lem` over what a profile says.

## What to build

| Kind      | Result                                               |
| --------- | ---------------------------------------------------- |
| `-b:exe`  | a program. This is the default.                      |
| `-b:lib`  | an archive for other linkers                         |
| `-b:dyn`  | a shared library                                     |
| `-b:obj`  | an object file                                       |
| `-b:asm`  | the machine code as text                             |
| `-b:llvm` | the code for LLVM as text                            |
| `-b:mir`  | the code of LEM between the source and LLVM, as text |

The last three are for [looking inside](debug.md#look-at-the-code). Libraries have the functions
with [`#[export]`](../lang/ffi.md#from-c).

## Errors

An error shows the place and its line. A note under it shows another place that belongs to it:

```text
src/main.em:5:5: error: `x` cannot change, because it is borrowed
    5 |     x = 2;
      |     ^
```

There is at most one error for each function, so that none follows from another. `lem` ends with 0
if all went well, and with 1 after an error or a failed test. `lem run` ends as the program does.
