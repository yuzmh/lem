# Working on Melo

Melo is a systems language, and this is its compiler, which is being written anew in Melo in
`cask/`. `melo.c` has the one in C that builds it. It checks owners, borrows and conditions on its
own form of a program, MIR, and makes machine code with LLVM. It is only for processors. Its
vectors, `Simd` in `core`, are arrays that LLVM computes with at once.

@CONTRIBUTING.md has the commands, the folders and the rules for every change. [How it
works](doc/how/stages.md) explains the stages, and [Decisions](doc/how/why.md) why they are so; read
them before you change a pass. This file only adds what these leave out.

## Checking a change

- Run one test with `ctest --preset release -R borrow`.
- After a change of MIR or of what checks it, run both fuzzers for longer than the tests do.
  Mistakes there make wrong programs, and not crashes.
- After a change of the language, run the examples of `doc/` too.
- Before a commit, run `cmake --build build -t check-format` and build without warnings.
- Run `cmake --preset release` after you add a file to `test/`. CMake reads these names only when it
  configures.

## Looking into a program

- `melo check -m FILE` prints the MIR, and `melo build -b llvm` the code for LLVM.
- `melo -d` reads symbols, as in `nm FILE | melo -d`.
- `melo check -c` shows the checks that stay, and `-t` the time of each step.

## Decisions

- An optimization stays only while a measurement shows that it pays. Delete one that does not.
- Use what LLVM already has before you write a pass.
- Melo uses the latest LLVM and supports no older one.
- Melo starts no other program to build one. What it needs is a library, and is loaded when it is
  used.
- `core` needs no library for C, and `std` uses it. `core` takes no memory, and `alloc` only takes
  it from the static with `#[global]`. The compiler knows none of them by name: what it needs of
  them has an attribute in `cask/sem/src/item/role.me`.
- Facts about processors and systems are in `cask/base/src/target.me`, and nowhere else.
- The language is not stable before 1.0. Rename or remove things directly: change the tests and
  `doc/`, and leave no old way behind.
- Fix the cause of a problem where it arises, not its symptom in a later stage.

## Writing

- Names are short and clear, and in `snake_case`: `is_open`, `type_of`. File names have no
  underscores or dashes, and files that belong together are in one folder with a short name.
- Separate the steps inside a function with blank lines.
- Code, comments and documentation are in plain English. Lines of Markdown and Python have at most
  100 characters, and those of C 80.
- Changes that users notice go to `CHANGELOG.md`, under "Not released" at the top.
