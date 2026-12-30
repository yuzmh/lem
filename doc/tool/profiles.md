# Profiles

A profile says how much work goes into a fast program, and how much into a fast build. The names are
those of Odin:

| Flag            | What it does                          | For                                       |
| --------------- | ------------------------------------- | ----------------------------------------- |
| `-o:none`       | no optimization at all                | the fastest build                         |
| `-o:minimal`    | the passes of LEM, and none of LLVM   | `run` and `test`, which use it by default |
| `-o:size`       | `Oz` and thin LTO                     | small programs                            |
| `-o:speed`      | `O3` and thin LTO                     | `build`, which uses it by default         |
| `-o:aggressive` | `O3` and full LTO, for this processor | the last bit of speed                     |

```sh
lem run                   # minimal
lem run -o:speed          # as fast as a build
lem build                 # speed, to out/speed/
lem build -o:aggressive   # to out/aggressive/
```

Each profile has its own folder in `out/`, so they do not overwrite one another.

## What stays the same

The meaning of a program does not depend on the profile. Checks for overflows, indices and
[conditions](../language/conditions.md) stay in all of them, and so does `assert!`. What the
compiler proves is proven in all of them, too: a function with `#[no_panic]` is fine in each profile
or in none.

If you want code that differs, use [`#[when(profile == "speed")]`](../language/attributes.md#when).

## The processor

A program runs on all processors of its kind, `x86-64` or ARM64, which means without the newest
instructions. `-a` allows more:

| Flag           | Runs on                                                                 |
| -------------- | ----------------------------------------------------------------------- |
| `-a x86-64`    | all with 64 bits. This is the default.                                  |
| `-a x86-64-v3` | those with AVX2, from about 2015 on                                     |
| `-a x86-64-v4` | those with AVX-512                                                      |
| `-a native`    | this one, and those that have all that it has. Default of `aggressive`. |

Other names are those that LLVM knows, such as `znver3`. A program with instructions that a
processor does not have is stopped by the system.

## LTO

The compiler divides a program into units, and compiles them at the same time. _Link-time
optimization_ (LTO) then looks across them:

| Flag      | Meaning                                                                 |
| --------- | ----------------------------------------------------------------------- |
| `-l:none` | each unit alone. It still gets copies of small functions that it calls. |
| `-l:thin` | units take what they need from each other, still at the same time       |
| `-l:full` | all units become one. The most thorough, and the slowest.               |

LTO is a part of LEM and LLVM, and needs no other linker. It works across packages, but not into
libraries of C.

## Change a profile

A section in [`package.lem`](package.md#profiles) changes a profile for a package, and a flag
changes it for one build:

```text
profile = none          # of run and test

[speed]
cpu = x86-64-v3
```

```sh
lem build -l:none -g
```
