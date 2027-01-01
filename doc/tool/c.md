# Programs as C

Melo can write a program as one file in C. A compiler for C makes the same program of it, also where
there is no Melo and no LLVM:

```sh
melo build -b c -p hello.c hello.me
cc -O2 -ffp-contract=off hello.c -o hello -lm
```

The first line of the file says how to build it. It has all that the program needs of `core`,
`alloc` and `std`, and includes no header.

## What it needs

- GCC or Clang. The file uses what both add to C, such as `__builtin_add_overflow`.
- The target that it was made for: `-x` chooses it, as for any build. A file for `linux/x86_64` does
  not compile for another one.
- `-ffp-contract=off`, as C may round `a * b + c` once and not twice. Without it, some floats have
  other last digits.
- `-masm=intel` if the program has instructions for x86 in `asm!`. The first line says so then.

## What stays the same

All checks are in the file, with their texts and places. What Melo has proven is not checked again.
The tests of the language and of the standard casks end in the same way as with LLVM.

## What does not work

- Targets that have the high byte first, such as `linux/s390x-gnu`.
- Numbers of 128 bits on processors of 32 bits, as C has none there. `print!` of a float uses them.

For your own computer, `melo build` is the better way: it is faster, it keeps what has not changed,
and LLVM gets to know more about the program than C can say.

Next: [Performance](perf.md).
