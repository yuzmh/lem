# Contributing

## Build and test

`cmake --workflow --preset release` configures, builds and tests everything.

| Command                                       | What it does                                   |
| --------------------------------------------- | ---------------------------------------------- |
| `cmake --build build`                         | builds what changed                            |
| `ctest --preset release -R borrow`            | runs the tests whose names contain `borrow`    |
| `cmake --workflow --preset debug`             | the same with checks of memory                 |
| `python3 test/fuzz.py build/debug/lem break 60` | breaks programs at random for a minute       |
| `python3 test/fuzz.py build/lem compare 2000` | compares the results of random programs        |
| `cmake --build build -t format`               | formats the code; `check-format` only looks    |
| `cmake --build build -t bench`                | measures against clang and rustc               |

## Where things are

| Folder      | What it has                                                                  |
| ----------- | ---------------------------------------------------------------------------- |
| `src/`      | the compiler; [How it works](doc/how.md) describes its files                  |
| `test/run/` | programs whose functions with `#[test]` have to pass, in debug and release    |
| `test/bad/` | programs with errors; `//! text` stands behind each line that has one         |
| `bench/`    | the measurements                                                              |

## Rules

- What can be C is C. Only what needs LLVM is C++, and only `emit.cc` includes its headers.
- Every function has a comment that says what it does. Comments in its body say why.
- New behavior has a test and a place in `doc/`. The examples there run as tests.
- A program that is accepted and should not be is the worst kind of mistake. It gets a line in
  `test/bad/` before it gets a fix.
- A claim about speed needs a measurement.
- Flags have one letter. There are no long ones.
