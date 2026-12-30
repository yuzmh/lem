# Profiles

A profile says how much work goes into a fast program, and how much into a fast build. Each has a
folder of its own in `out/`:

| Flag      | What it does                          | For                                       |
| --------- | ------------------------------------- | ----------------------------------------- |
| `-o:none` | no optimization at all                | the fastest build                         |
| `-o:min`  | the passes of LEM, and none of LLVM   | `run` and `test`, which use it by default |
| `-o:size` | `Oz` and thin LTO                     | small programs                            |
| `-o:fast` | `O3` and thin LTO                     | `build`, which uses it by default         |
| `-o:max`  | `O3` and full LTO, for this processor | the last bit of speed                     |

```sh
lem run              # min
lem run -o:fast      # as fast as a build
lem build            # fast, to out/fast/
lem build -o:max     # to out/max/
```

## What stays the same

The meaning of a program does not depend on the profile. Checks for overflows, indices and
[conditions](../language/conditions.md) stay in all of them, and so does `assert!`. What the
compiler proves is proven in all of them, too: a function with `#[no_panic]` is fine in each profile
or in none.

If you want code that differs, use [`#[when(profile == "fast")]`](../language/attributes.md#when).

## The processor

A program runs on all processors of its kind, so it has no newer instructions. `-a` allows more. For
x86-64:

| Flag           | Runs on                                                          |
| -------------- | ---------------------------------------------------------------- |
| `-a x86-64`    | all with 64 bits. This is the default.                           |
| `-a x86-64-v3` | those with AVX2, from about 2015 on                              |
| `-a x86-64-v4` | those with AVX-512                                               |
| `-a native`    | this one, and those that have all that it has. Default of `max`. |

`lem cpus` lists all others, such as `znver3` or `cortex-a72`. `-i` adds features and `-u` removes
some: [Processors and features](targets.md#processors-and-features). A program with instructions
that a processor does not have is stopped by the system.

## LTO

The compiler divides a program into units, and compiles them at the same time. _Link-time
optimization_ (LTO) then looks across them:

| Flag      | Meaning                                                                 |
| --------- | ----------------------------------------------------------------------- |
| `-l:none` | each unit alone. It still gets copies of small functions that it calls. |
| `-l:thin` | units take what they need from each other, still at the same time       |
| `-l:full` | all units become one. The most thorough, and the slowest.               |

LTO is a part of LEM and LLVM, and needs no other linker. It works across casks, but not into
libraries of C.

## Change a profile

A section in [`cask.lem`](cask.md#profiles) changes a profile for a cask, and a flag changes it for
one build:

```text
profile = none          # of run and test

[fast]
cpu = x86-64-v3
```

```sh
lem build -l:none -g
```
