# Working on LEM

@CONTRIBUTING.md has the commands, the folders and the rules for every change.
[How it works](doc/how.md) explains the stages, and [Decisions](doc/decisions.md) why they are so.
[Missing](doc/language.md#missing) is the list of what to do next.

- `lem check -m FILE` prints the MIR, `-l` with `build` prints LLVM IR, `-t` shows times, and `-c`
  shows the checks that stay.
- After a change in `own.c` or `prove.c`, run both fuzzers for longer than the tests do. Mistakes
  there make wrong programs, and not crashes.
- LEM only is for processors. It uses the latest LLVM and supports no older one.
- There is no standard library, and tests must not need one.
- Code, comments and documentation are in plain English, with at most 100 characters in a line of
  Markdown or Python, and 80 in C.
