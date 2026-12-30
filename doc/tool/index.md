# The command

`lem` is one command for all work on a program. Its first argument says what to do:

| Command              | What it does                                                             |
| -------------------- | ------------------------------------------------------------------------ |
| `lem new NAME`       | makes a [package](package.md) in a new folder                            |
| `lem init`           | makes one in this folder                                                 |
| `lem build [FILE]`   | builds the package, or one file                                          |
| `lem run [FILE]`     | builds and runs it. Arguments for the program follow `--`.               |
| `lem check [FILE]`   | only looks for errors                                                    |
| `lem test [FILE]`    | runs the [tests](tests.md)                                               |
| `lem bench [FILE]`   | runs the [measurements](tests.md#measurements)                           |
| `lem clean`          | removes what `lem` has made                                              |
| `lem update`         | renews the exact versions of the [dependencies](package.md#dependencies) |
| `lem tree`           | shows the dependencies, and theirs                                       |
| `lem version`        | the version of `lem`                                                     |
| `lem help [COMMAND]` | all commands, or all about one                                           |

A first letter is enough for the ones that are used most: `b` for `build`, `r` for `run`, `c` for
`check`, and `t` for `test`.

```sh
lem new hello
cd hello
lem r
lem t -f parse
lem b -o:aggressive
lem run tool.em -- first second
```

A single file needs no package. It is a program with its own `main`, and can use the files next to
it as [modules](../language/modules.md).

## Flags

Flags have one letter. Those with a choice take it behind a colon, and those with a value take it as
the next argument.

| Flag                            | Meaning                                                      |
| ------------------------------- | ------------------------------------------------------------ |
| `-o:PROFILE`                    | how much to optimize: a [profile](profiles.md)               |
| `-l:none`, `-l:thin`, `-l:full` | whether to [optimize across the program](profiles.md#lto)    |
| `-a CPU`                        | the processor: `native`, `x86-64-v3`, and so on              |
| `-g`                            | adds [information for debuggers](debug.md#debuggers)         |
| `-b:KIND`                       | [what to build](#what-to-build)                              |
| `-p PATH`                       | where the result goes                                        |
| `-d:NAME=VALUE`                 | a value for [`#[when(...)]`](../language/attributes.md#when) |
| `-j N`                          | uses `N` threads, and else all                               |
| `-f TEXT`                       | only tests and measurements with `TEXT` in their name        |
| `-k`                            | keeps going: runs all tests, also after one has failed       |
| `-c`                            | shows the checks that stay for run time                      |
| `-t`                            | shows how long each step takes                               |
| `-v`, `-q`                      | says more, or less                                           |
| `-w`                            | makes errors of warnings                                     |
| `-l`                            | with `new` and `init`: makes a library                       |

A flag wins over `package.lem`, and `package.lem` over what a profile says.

## What to build

| Kind      | Result                                               |
| --------- | ---------------------------------------------------- |
| `-b:exe`  | a program. This is the default.                      |
| `-b:lib`  | an archive for other linkers, `.a`                   |
| `-b:dyn`  | a shared library, `.so`                              |
| `-b:obj`  | an object file, `.o`                                 |
| `-b:asm`  | the machine code as text                             |
| `-b:llvm` | the code for LLVM as text                            |
| `-b:mir`  | the code of LEM between the source and LLVM, as text |

The last three are for [looking inside](debug.md#look-at-the-code). Libraries have the functions
with [`#[export]`](../language/ffi.md#from-c).

## Errors

An error shows the file, the line, the column and the text of the line. A note under it shows
another place that belongs to it. Two examples:

```text
src/main.em:9:5: error: `x` cannot change, because it is borrowed
src/main.em:14:17: error: expected `u8`, but this is `u16`
```

There is at most one error for each function, so that none follows from another one. `lem` ends with
0 if all went well, and with 1 after an error or a failed test. `lem run` ends as the program does.
