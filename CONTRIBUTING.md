# Contributing

Bugs, ideas and changes are welcome. For a large change, open an issue first.

## Build and test

[Install](doc/install.md) lists what is needed. `make -j` builds the compiler once, as
`out/max/melo`. After that, it builds and tests itself:

| Command, with `melo` for `out/max/melo`            | What it does                             |
| -------------------------------------------------- | ---------------------------------------- |
| `melo build -k melo`                               | builds the compiler, and its part in C++ |
| `melo test`                                        | runs all tests                           |
| `melo test -k melo -f errors`                      | only those with `errors` in their names  |
| `melo test cask/melo/test/run/borrow.me`           | tests one program                        |
| `melo fmt cask/sem/src`                            | formats sources; `-c` only looks         |
| `python3 cask/melo/test/fuzz.py MELO compare 2000` | compares results of random programs      |
| `python3 cask/melo/test/fuzz.py MELO break 60`     | breaks programs at random for a minute   |
| `python3 cask/melo/test/edits.py MELO . 60`        | compares checks with and without a cache |
| `python3 cask/melo/bench/speed/run.py MELO`        | measures against clang and rustc         |
| `mkdocs serve`                                     | shows the docs; needs `doc/req.txt`      |

`out/first/melo` is the same compiler with all its checks, which is better for random programs.

## Where things are

| Folder                          | What it has                                                      |
| ------------------------------- | ---------------------------------------------------------------- |
| `cask/`                         | the compiler in Melo; see [its casks](doc/how/stages.md#source)  |
| `Makefile`, `boot.sum`          | build the first compiler, from a file in C that Melo wrote       |
| `cask/llvm/cpp/`                | what calls LLVM and LLD, in C++                                  |
| `std/`                          | the casks `core`, `std` and `alloc`, in Melo, with their tests   |
| `cask/*/test/`                  | the tests of each cask; those of `melo` start the compiler       |
| `cask/melo/test/run/`           | programs whose `#[test]` functions pass, optimized and not       |
| `cask/melo/test/bad/`           | wrong programs; `//! text` stands behind each line with an error |
| `cask/melo/test/{cask,target}/` | what the tests in `cask.me` and `target.me` copy and build       |
| `proof/`                        | the rules for borrows, proven in Lean, and their checker         |
| `cask/melo/bench/`              | the measurements                                                 |
| `doc/`                          | the documentation, whose examples run as tests                   |

## Rules

- New code is in Melo. Only `cask/llvm/cpp/` is C++ and includes the headers of LLVM.
- The compiler may only use what the one in `boot.sum` knows. Who changes that writes the files anew
  with `melo build -b c -k melo -x TARGET`, for each system.
- The compiler has one word for each idea, and the short one: `ty` type, `val` value, `func`
  function, `stmt` statement, `expr` expression, `pat` pattern, `decl` declaration, `loc` local,
  `cst` constant, `arg` argument, `param` parameter.
- Every function has a comment that says what it does. Comments in its body say why.
- New behavior has a test, and a place in `doc/`. The examples there and in `README.md` run as
  tests: a block marked `rust` compiles without the others. Mark parts, and what has to fail, as
  `melo`.
- A program that is accepted and should not be is the worst kind of mistake. It gets a line in
  `cask/melo/test/bad/` before it gets a fix.
- A claim about speed needs a measurement, with the old and the new version in turns.
- Flags have one letter. There are no long ones.
