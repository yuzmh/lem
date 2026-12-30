# Language guide

LEM looks like Rust: it has owners and references, enums with values, `match`, traits and `<>`. This
guide explains all of it, and dwells on what is different. The [quick start](../start.md) shows the
main parts on one page. Every page can be read alone, and each of its examples is a program that
compiles without the others.

A file `name.em` has _items_: functions, types, constants, macros and modules, in any order. Text
behind `//` and between `/*` and `*/` is a comment.

**Basics**

- [Values and types](values.md): numbers, texts, arrays, conversions, and loops.
- [Ownership](ownership.md): moves, borrows, and when a value ends.
- [Structs and enums](structs.md): your own types, and their layout in memory.
- [Patterns](patterns.md): `match`, `if let`, and taking values apart.
- [Functions and closures](functions.md): functions as values, and `?`.
- [Generics and traits](generics.md): one function for many types.
- [Modules](modules.md): files, names, and who sees them.

**Safety**

- [Conditions](conditions.md): refinements, contracts, invariants and proofs.
- [Effects and unsafe](effects.md): what a function may do.
- [Features](features.md): what a scope may use.
- [Attributes](attributes.md): the table of all of them.

**At compile time**

- [Constants](constants.md): functions that the compiler runs.
- [Macros and derives](macros.md): code that writes code.

**Hardware and systems**

- [Generators and tasks](generators.md): functions that wait in the middle.
- [Vectors](simd.md): many numbers at once.
- [Atomics](atomics.md): memory that threads share.
- [Assembly](assembly.md): single instructions.
- [C and other languages](ffi.md): calls in both directions.

The [cookbook](cookbook.md) has complete programs to copy, and the [reference](reference.md) lists
every word, type, operator and function.
