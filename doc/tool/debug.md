# Debugging

Most mistakes are errors when the program is compiled. What is left ends it at the first wrong step,
and not later with wrong data.

## Errors of the compiler

| The error says                                | Change                                                                                        |
| --------------------------------------------- | --------------------------------------------------------------------------------------------- |
| `x` has no value here                         | it was moved before. Borrow it with `&` there, or copy it.                                    |
| `x` cannot change, because it is borrowed     | use the reference for the last time before the change                                         |
| `x` cannot end here                           | the reference lives longer than the value. Move the value out of the block.                   |
| a `T` cannot be moved out of what contains it | take it apart with a [pattern](../language/patterns.md#taking-apart), or borrow it            |
| expected `u8`, but this is `u16`              | convert with `as`                                                                             |
| nothing proves that ... never happens here    | test it with `if`, or move it into [`pre`](../language/conditions.md#before-and-after-a-call) |
| this call breaks a condition of the function  | the arguments are never right for its `pre`                                                   |
| ... needs `#[unsafe(mem)]`                    | say so at the smallest place, and make sure that it is right                                  |
| this does not cover all values                | add an arm, or `_`                                                                            |
| nothing tells the type                        | write it, as in `let x: u8` or `f::<u8>()`                                                    |
| ... is forbidden here                         | a [scope](../language/features.md) around it forbids the feature                              |

There is one error for each function. Correct it, and the next one shows.

## When a program ends

A failed check stops the program with the signal `SIGABRT`. Build with `-g`, and a debugger shows
the line and what led there.

## Debuggers

`-g` adds information about lines, functions and variables, in the format DWARF. GDB and LLDB read
it:

```sh
lem build -o:none -g
gdb out/none/app
```

Take `-o:none` with it, or the optimizer removes variables and changes the order of lines. To find
where a fast program spends its time, use `-g` with `-o:speed` and `perf`:

```sh
lem build -g
perf record out/speed/app
perf report
```

`debug = yes` in a [profile](package.md#profiles) turns it on for good.

## Looking at values

There is no function that prints. Declare `puts` of C, or copy the [one for
numbers](../language/cookbook.md#print-a-number). A test that fails shows what was printed.

## Look at the code

The stages of the compiler can be printed as text:

| Command                 | What it shows                                      |
| ----------------------- | -------------------------------------------------- |
| `lem check -c`          | each check that stays for run time, with its place |
| `lem check -b:mir FILE` | MIR, after all macros and with all drops           |
| `lem build -b:llvm`     | the code for LLVM                                  |
| `lem build -b:asm`      | the machine code                                   |
| `lem build -t`          | the time of each step                              |

[How it works](../how/pipeline.md) explains the stages.
