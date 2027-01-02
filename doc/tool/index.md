# The command melo

On this page: what `melo` can do, and how it reports errors. All flags are in the
[reference](../ref/flags.md).

`melo` is one command for all work on a program. Its first argument says what to do:

| Command                  | What it does                                                       |
| ------------------------ | ------------------------------------------------------------------ |
| `melo new PATH`          | makes a [cask](cask.md) in a new folder, or in this one with `.`   |
| `melo build [FILE]`, `b` | builds the cask, or one file                                       |
| `melo run [FILE]`, `r`   | builds and runs it; arguments for the program follow `--`          |
| `melo check [FILE]`, `c` | only looks for errors                                              |
| `melo test [FILE]`, `t`  | runs the [tests](test.md)                                          |
| `melo bench [FILE]`      | runs the [measurements](bench.md)                                  |
| `melo fmt [PATH]`, `f`   | writes the sources in the usual form; `-c` only looks              |
| `melo add PLACE`, `a`    | adds a [dependency](dep.md) to `cask.melo`                         |
| `melo install`, `i`      | builds a program for use in all folders                            |
| `melo prune`, `p`        | removes what [no program needs](cache.md#make-it-smaller) any more |
| `melo clean`             | removes `out/`, with programs and the cache                        |
| `melo update`, `u`       | takes the newest versions of the [dependencies](dep.md#casklock)   |

`melo -h` lists them, `melo build -h` explains one, `melo -v` tells the version, and `melo -d` reads
the [symbols](../how/sym.md) in a text.

```sh
melo r
melo t -f parse
melo b -o max
melo run tool.me -- first second
```

A single file needs no cask. It is a program with its own `main`, and can use the files next to it
as [modules](../tour/modules.md).

## Generating documentation

`melo check -g FILE` prints Markdown for the public items in a checked file. Leave out `FILE`
to check a cask, or use `-k` to choose one in a workspace. Each item has its path, the comments
above it and the head of its declaration. Diagnostics go to standard error.

```sh
melo check -g -k syn > syn.md
```

## Errors

An error shows the place and its line. A note under it shows another place that belongs to it:

```text
src/main.me:5:5: error: `x` cannot change, because it is borrowed
    5 |     x = 2;
      |     ^
```

There is at most one error for each function, so that none follows from another. `melo` ends with 0
if all went well, and with 1 after an error or a failed test. `melo run` ends as the program does.

Next: [Casks](cask.md).
