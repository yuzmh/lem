# Contributing

Bugs, ideas and changes are welcome. For a large change, open an issue first.

## Build and test

[Install](doc/install.md) lists what is needed. This configures, builds and tests everything:

```sh
cmake --workflow --preset release
```

| Command                                         | What it does                                               |
| ----------------------------------------------- | ---------------------------------------------------------- |
| `cmake --build build`                           | builds what changed                                        |
| `ctest --preset release -R borrow`              | runs the tests whose names contain `borrow`                |
| `cmake --workflow --preset debug`               | the same with checks of memory                             |
| `python3 test/fuzz.py build/debug/lem break 60` | breaks programs at random for a minute                     |
| `python3 test/fuzz.py build/lem compare 2000`   | compares the results of random programs                    |
| `cmake --build build -t format`                 | formats the code; `check-format` only looks                |
| `cmake --build build -t bench`                  | measures against clang and rustc                           |
| `cmake --build build -t fast`                   | builds a faster `lem` in `build/fast`, from its own runs   |
| `mkdocs serve`                                  | shows the documentation; `doc/req.txt` lists what it needs |

## Where things are

| Folder                       | What it has                                                                  |
| ---------------------------- | ---------------------------------------------------------------------------- |
| `src/`                       | the compiler; [How it works](doc/how/stages.md#source) describes its folders |
| `std/`                       | the casks `core`, `std` and `alloc`, written in LEM, each with its tests     |
| `test/run/`                  | programs whose functions with `#[test]` have to pass, optimized and not      |
| `test/bad/`                  | programs with errors; `//! text` stands behind each line that has one        |
| `test/cask/`, `test/target/` | whole casks and other targets, each with a `test.cmake` that says what to do |
| `bench/`                     | the measurements                                                             |
| `doc/`                       | the documentation, whose examples run as tests                               |

## Rules

- What can be C is C. Only what needs LLVM is C++, and only `src/emit` includes its headers.
- Every function has a comment that says what it does. Comments in its body say why.
- New behavior has a test, and a place in `doc/`. The examples there run as tests: a block marked
  `rust` compiles without the others. Mark parts, and what has to fail, as `text`.
- A program that is accepted and should not be is the worst kind of mistake. It gets a line in
  `test/bad/` before it gets a fix.
- A claim about speed needs a measurement, with the old and the new version in turns.
- Flags have one letter. There are no long ones.
