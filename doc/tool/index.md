# The command lem

On this page: what `lem` can do, and how it reports errors. All flags are in the
[reference](../ref/flags.md).

`lem` is one command for all work on a program. Its first argument says what to do:

| Command                 | What it does                                                       |
| ----------------------- | ------------------------------------------------------------------ |
| `lem new PATH`          | makes a [cask](cask.md) in a new folder, or in this one with `.`   |
| `lem build [FILE]`, `b` | builds the cask, or one file                                       |
| `lem run [FILE]`, `r`   | builds and runs it; arguments for the program follow `--`          |
| `lem check [FILE]`, `c` | only looks for errors                                              |
| `lem test [FILE]`, `t`  | runs the [tests](test.md)                                          |
| `lem bench [FILE]`      | runs the [measurements](bench.md)                                  |
| `lem add PLACE`, `a`    | adds a [dependency](dep.md) to `cask.lem`                          |
| `lem prune`, `p`        | removes what [no program needs](cache.md#make-it-smaller) any more |
| `lem clean`             | removes `out/` and `.lem/`                                         |
| `lem update`, `u`       | takes the newest versions of the [dependencies](dep.md#casklock)   |

`lem -h` lists them, `lem build -h` explains one, `lem -v` tells the version, and `lem -d` reads the
[symbols](../how/sym.md) in a text.

```sh
lem r
lem t -f parse
lem b -o max
lem run tool.em -- first second
```

A single file needs no cask. It is a program with its own `main`, and can use the files next to it
as [modules](../tour/modules.md).

## Errors

An error shows the place and its line. A note under it shows another place that belongs to it:

```text
src/main.em:5:5: error: `x` cannot change, because it is borrowed
    5 |     x = 2;
      |     ^
```

There is at most one error for each function, so that none follows from another. `lem` ends with 0
if all went well, and with 1 after an error or a failed test. `lem run` ends as the program does.

Next: [Casks](cask.md).
