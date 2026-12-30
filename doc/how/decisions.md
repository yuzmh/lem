# Decisions

Why LEM is as it is, with the measurements behind it. All numbers are from a Ryzen 5 5500 with 12
threads, Linux, and LLVM 23.1.7. They were taken with version 0.1.

## The language

**Borrowing is inferred from bodies.** This removes lifetimes from the language. The price is that a
body is a part of the interface.

**Checks stay in fast builds.** They are the definition of `+` and `a[i]`. `+%` is there for those
who want to wrap, and `#[no_panic]` for those who want a proof.

**Macros are functions.** They share the engine of `const fn`, so there is no second language to
learn, and none to write.

**Trees in macros, not types.** A macro that could ask for types would need an order in which types
become known. A derive writes calls, and the types are checked in what it made.

**Generators, and nothing more for tasks.** A task is a generator without values. An executor is a
matter of a library, and `async` would only be another word.

**`core` is a cask, and the compiler knows no name of it.** Attributes such as `#[op("+")]` say what
a declaration is for. So others can replace `core`, or write programs without it, and nothing about
operators, drops or loops is hidden in the compiler.

**`core` takes no memory, and `alloc` has an allocator that only the program replaces.** Rust has
the same division, but `alloc` there needs a line `extern crate` and an allocator before it works
without `std`. Here a path is enough, and a missing allocator is one clear error.

**No vectors of their own.** LLVM makes them from loops. A type for them was in LEM once, and was
more to maintain than it was worth.

## The compiler

**One typed form, MIR.** A second one between the tree and MIR would only repeat the types. The walk
that checks also writes.

**No MLIR.** One language with one level of optimization gains nothing from it.

**LLVM and Z3 are loaded when they are needed.** Linked, they cost 6.5 ms and 3.3 ms at each start,
also for `lem check`. libgit2 follows the same rule.

**Z3 gets integers, not bit vectors.** A warm query takes 0.06 ms against 0.5 ms. Ranges prove that
a number fits before it is one.

**No other programs.** Starting a linker or `git` takes time, and gives another version of it on
each computer. LLD, LLVM and libgit2 are libraries.

## Builds

**No passes of LLVM for `run` and `test`, and `O3` for `build`.** For 400 functions, in ms
(`cmake --build build -t benchllvm`):

| Passes | Code generator |  IR | Passes | Code |
| ------ | -------------- | --: | -----: | ---: |
| none   | level 0        | 1.6 |      0 |   19 |
| none   | level 1        | 1.5 |      0 |  184 |
| `O1`   | level 1        |     |    726 |  948 |
| `O2`   | level 2        |     |   1299 | 1769 |
| `O3`   | level 3        |     |   1492 | 2079 |

Version 0.1 used `O2` for fast programs. `O3` takes 16 % longer here, and `lem build` is for
programs that are used more often than they are built. `-o:min` is there for all other builds.

**64 functions in a unit.** For 2000 functions, optimized with `O2`: 512 take 1.54 s, 256 take 1.14
s, 128 take 1.14 s and 64 take 0.99 s, which also needs the least memory.

**Copies of small functions end after three calls.** Without an end, a chain of 2000 calls was
copied to all units, and an optimized build took 4.2 s instead of 1.5 s.

**The whole front end runs each time.** It takes about 1 ms for 1000 lines. Finding out what could
be left out would cost as much, and could be wrong.

## Casks

**A format of its own for `cask.lem`.** Version 0.1 used attributes in a file of LEM. That needed
quotes, brackets and a compiler to read it. Now each line is a key and a value, which any script can
read and write.

**One line for each cask in `cask.lock`.** Changes of it are easy to read and to merge.

**Short names for profiles.** They say what a build is for, and not only which level LLVM gets.

## Targets

**Names have two or three parts.** The vendor in the names of LLVM says nothing, and the system
decides most of the rest. One table in `src/base/target.c` has all facts about processors, and
another one those about systems.

**The machine for constants uses the memory layout of the target.** So a constant for a processor
with 32 bits is the same as at run time. Its memory lies below 4 GB then, where addresses fit.

**128-bit divisions become instructions** where no library has them. So a program without a library
for C still links.
