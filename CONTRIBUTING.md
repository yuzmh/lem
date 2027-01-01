# Contributing

Bugs, ideas and changes are welcome. For a large change, open an issue first.

## Build and test

[Install](doc/install.md) lists what is needed. This configures, builds and tests everything:

```sh
cmake --workflow --preset release
```

| Command                                          | What it does                                |
| ------------------------------------------------ | ------------------------------------------- |
| `cmake --build build`                            | builds what changed                         |
| `ctest --preset release -R borrow`               | runs the tests with `borrow` in their names |
| `cmake --workflow --preset debug`                | the same with checks of memory              |
| `python3 test/fuzz.py build/debug/melo break 60` | breaks programs at random for a minute      |
| `python3 test/fuzz.py build/melo compare 2000`   | compares results of random programs         |
| `cmake --build build -t format`                  | formats C code; `check-format` only looks   |
| `cmake --build build -t bench`                   | measures against clang and rustc            |
| `cmake --build build -t fast`                    | builds a faster `melo` in `build/fast`      |
| `mkdocs serve`                                   | shows the docs; needs `doc/req.txt`         |

## Where things are

| Folder                       | What it has                                                       |
| ---------------------------- | ----------------------------------------------------------------- |
| `src/`                       | the compiler in Melo; see [its folders](doc/how/stages.md#source) |
| `melo.c`, `llvm/`            | the one in C that builds it, and what needs LLVM                  |
| `std/`                       | the casks `core`, `std` and `alloc`, in Melo, with their tests    |
| `test/run/`                  | programs whose `#[test]` functions pass, optimized and not        |
| `test/bad/`                  | wrong programs; `//! text` stands behind each line with an error  |
| `test/cask/`, `test/target/` | whole casks and targets; a `test.cmake` says what to do           |
| `proof/`                     | the rules for borrows, proven in Lean, and their checker          |
| `bench/`                     | the measurements                                                  |
| `doc/`                       | the documentation, whose examples run as tests                    |

## Rules

- New code is in Melo. `melo.c` only gets fixes, and only `llvm/` is C++ and
  includes the headers of LLVM.
- Every function has a comment that says what it does. Comments in its body say why.
- New behavior has a test, and a place in `doc/`. The examples there and in `README.md` run as
  tests: a block marked `rust` compiles without the others. Mark parts, and what has to fail, as
  `melo`.
- A program that is accepted and should not be is the worst kind of mistake. It gets a line in
  `test/bad/` before it gets a fix.
- A claim about speed needs a measurement, with the old and the new version in turns.
- Flags have one letter. There are no long ones.
