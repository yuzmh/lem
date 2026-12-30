# How the compiler works

```text
file.em -> lex.re -> parse.c -> tree -> gen.c, match.c -> MIR -> own.c -> mir.c -> prove.c
        -> build.c (keys, cache) -> emit.cc -> LLVM -> LLD -> program
```

| File                | What it does                                                                |
| ------------------- | --------------------------------------------------------------------------- |
| `lem.h`             | all declarations that the files share                                       |
| `base.c`            | memory, tables, hashes, names, files and errors                             |
| `lex.re`, `parse.c` | tokens, and the tree                                                        |
| `type.c`            | types, each with one number, and their layout                               |
| `item.c`            | modules, impls, features, attributes and paths                              |
| `gen.c`, `match.c`  | checks the types of a function and writes its MIR in one walk               |
| `mir.c`             | the graph of blocks, SSA, and removal of what nobody needs                  |
| `own.c`             | which values are there, where they are dropped, and what references borrow  |
| `prove.c`           | conditions: ranges, then chains of facts, then Z3                           |
| `eval.c`            | runs MIR for constants and macros                                           |
| `build.c`           | effects, keys, units, threads and the cache                                 |
| `emit.cc`           | LLVM IR from MIR, and calls of LLVM and LLD; it is a library of its own     |
| `main.c`            | the commands, packages and tests                                            |

**Data.** One process compiles one program, so the tables are global. They are reserved once and
never move. Everything is a number in a table, and 0 is none.

**Errors.** An error leaves the function in work, and the next one goes on. So there is at most one
error for each function.

**Ownership.** `own.c` runs on MIR before SSA. A forward pass finds which locals may or may not have
a value, and turns drops into nothing, a call, or a call with a flag. Then each local with
references has a set of loans, and an access to a place is an error if a loan of it is in the set of
a local that is still read later, or by the same statement. The loans of parameters that reach the
result are the summary for callers; in recursion it is all of them.

**Conditions.** `prove.c` walks the tree of dominators. Each value is an expression with a range,
and each branch and passed check adds a fact. Z3 only gets conditions that somebody wrote, and those
in `#[no_panic]`, with a limit in its own steps, so that the answer does not depend on the machine.

**The cache.** The front end always runs, as it takes about 1 ms for 1000 lines. The key of a unit
is a hash of all that LLVM sees of its functions, and of `lem`, `liblemgen.so` and LLVM themselves.
Units are parts of a module, divided by a hash of the names. They get copies of small functions of
other units, at most three calls deep. If no file has changed, not even one that was looked for and
missing, nothing runs at all.
