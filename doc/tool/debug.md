# Debugging

On this page: reading errors, finding out why a program ended, and using a debugger.

Most mistakes are errors when the program is compiled. What is left ends it at the first wrong step,
and not later with wrong data.

## Errors of the compiler

| The error says                                  | Change                                                                                  |
| ----------------------------------------------- | --------------------------------------------------------------------------------------- |
| `x` has no value here                           | it was moved before. Borrow it with `&` there, or copy it.                              |
| `x` cannot change, because it is borrowed       | use the reference for the last time before the change                                   |
| `x` cannot end here                             | the reference lives longer than the value. Move the value out of the block.             |
| a `T` cannot be moved out of what contains it   | take it apart with a [pattern](../tour/patterns.md#in-let-and-parameters), or borrow it |
| expected `u8`, but this is `u16`                | convert with `as`                                                                       |
| expected `u8`, but the `;` behind this drops it | remove the `;`: the last expression without one is the result                           |
| nothing proves that ... never happens here      | test it with `if`, or move it into [`pre`](../tour/contracts.md#before-a-call)          |
| this call breaks a condition of the function    | the arguments are never right for its `pre`                                             |
| ... needs `unsafe`                              | say so at the smallest place, and make sure that it is right                            |
| this does not cover all values                  | add an arm, or `_`                                                                      |
| nothing tells the type                          | write it, as in `let x: u8` or `f::<u8>()`                                              |
| ... is forbidden here                           | a scope around it has [`forbid(unsafe)`](../tour/features.md)                           |

An error can follow from another one. So correct the first one first.

## When a program ends

A failed check ends the program with the signal `SIGABRT`, and says where it was:

```text
the index is 5, and the length 2
src/main.me:7:16: this index is out of bounds
```

The profiles `raw` and `dev` tell the index and the length, too.

## Debuggers

`-g` adds information in the format DWARF. GDB and LLDB read it:

```sh
melo build -o raw -g
gdb out/raw/app
```

They show lines, functions, variables and types: an enum with the values of its variant, a slice
with its elements, a text, and a [generator](../tour/iter.md) with the variables in it.

```text
(gdb) bt
#4  show (s=..., all=..., i=5) at src/main.me:7
#5  main () at src/main.me:10
(gdb) info args
s = Shape::Box{w: 3, name: "abc"}
all = &[u32] [7, 8]
```

Expressions are written as in Melo, such as `print *p` or `print all.length`. To the debugger the
language is Rust, since none knows Melo.

- With `raw` and `dev`, each variable can be read at any time in its scope.
- With the other profiles, a variable that the optimizer removed is `<optimized out>`, and the order
  of lines changes. This is still enough for a stack, and for `perf`:

```sh
melo build -g
perf record out/max/app
perf script | melo -d
perf report
```

A build with `-g` takes about a third longer. The information is in the program file, and never
changes the code of the profiles above `dev`.

`debug = yes` in a [profile](../ref/cask.md#sections) turns it on for good.

## Looking at values

`dbg!(x)` writes `x` with its place and returns it. `println!` writes a
[text with holes](../cask/form.md). Your own types need [`Debug`](../tour/derives.md):

```rust
#[derive(Debug)]
struct Point {
    x: i32,
    y: i32,
}

#[test]
fn prints() {
    println!("p is {} and n is {}", Point { x: 1, y: -2 }, 2.5f64);
}
```

`print!` ends without a new line, and `eprint!` and `eprintln!` write to the output for errors.

## Look at the code

The stages of the compiler can be printed as text:

| Command              | What it shows                                      |
| -------------------- | -------------------------------------------------- |
| `melo check -c`      | each check that stays for run time, with its place |
| `melo check -m`      | MIR as it was checked, with all drops              |
| `melo build -b mir`  | MIR after its passes                               |
| `melo build -b llvm` | the code for LLVM                                  |
| `melo build -b asm`  | the machine code                                   |
| `melo build -b c`    | the program [as C](c.md)                           |
| `melo build -t`      | the time of each step                              |

[How it works](../how/stages.md) explains the stages.

Next: [Programs as C](c.md), or [In an editor](editor.md).
