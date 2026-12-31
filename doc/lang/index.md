# Language guide

LEM looks like Rust: it has owners and references, enums with values, `match`, traits and `<>`. This
guide explains all of it. The [quick start](../start.md) shows the main parts on one page. Each
example is a program that compiles without the others.

A file `name.em` has _items_: functions, types, constants, macros and modules, in any order. Text
behind `//` and between `/*` and `*/` is a comment.

**Basics**

- [Values and types](value.md): numbers, texts, arrays, conversions, and loops.
- [Ownership](own.md): moves, borrows, and when a value ends.
- [Structs and enums](struct.md): your own types, and their layout in memory.
- [Patterns](match.md): `match`, `if let`, and taking values apart.
- [Functions and closures](fn.md): functions as values, and `?`.
- [Generics and traits](generic.md): one function for many types.
- [Modules](mod.md): files, names, and who sees them.

**Safety**

- [Conditions](cond.md): refinements, contracts, invariants and proofs.
- [Effects and unsafe](effect.md): what a function may do.
- [Features](feat.md): what a scope may use.
- [Attributes](attr.md): the table of all of them.

**At compile time**

- [Constants](const.md): functions that the compiler runs.
- [Macros and derives](macro.md): code that writes code.

**The standard casks**

- [The cask core](core.md): what is always there, and how to replace it.
- [The cask std](std.md): the terminal, floats and sorting, with a library for C.
- [Memory from the heap](alloc.md): lists, texts, boxes, arenas, and your own allocator.

**Hardware and systems**

- [Generators and tasks](gen.md): functions that wait in the middle.
- [Atomics](atomic.md): memory that threads share.
- [Assembly](asm.md): single instructions.
- [C and other languages](ffi.md): calls in both directions.

The [cookbook](cook.md) has complete programs to copy, and the [reference](ref.md) lists every word,
type, operator and function.
