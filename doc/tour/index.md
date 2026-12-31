# Tour of the language

The tour goes through Melo from the beginning, one idea on each page or section. Read it in order:
each page only uses what came before. It assumes that you have written programs in some language,
and nothing about Rust or C.

Every block of code that is colored is a program of its own. Copy it into a file `try.me`, and run
`melo test try.me` if it has a function with `#[test]`, or `melo run try.me` if it has a `main`. A
test is used in most examples, because `assert!` shows in the code what the values are.

Plain blocks show a part of a program, or code that is **wrong on purpose**. There, a comment
`// error:` gives the message of the compiler.

## The parts

| Part                 | Pages                                                                               |
| -------------------- | ----------------------------------------------------------------------------------- |
| Basics               | [Variables](vars.md), [Numbers](numbers.md), [Control flow](flow.md),               |
|                      | [Functions](funcs.md), [Arrays and slices](arrays.md), [Texts and tuples](texts.md) |
| Your own types       | [Structs](structs.md), [Enums](enums.md), [Patterns](match.md),                     |
|                      | [More patterns](patterns.md), [Missing values and errors](errors.md)                |
| Ownership            | [Owners](moves.md), [References](borrow.md), [What functions return](returns.md),   |
|                      | [The end of a value](drop.md)                                                       |
| Abstraction          | [Generics](generics.md), [Traits](traits.md), [Operators](operators.md),            |
|                      | [Closures](closures.md), [Loops and generators](iter.md), [Objects](objects.md),    |
|                      | [Modules](modules.md)                                                               |
| Safety               | [Refinements](refine.md), [Contracts](contracts.md), [Proofs](proofs.md),           |
|                      | [Effects](effects.md), [Unsafe code](unsafe.md), [Features](features.md)            |
| At compile time      | [Constants](consts.md), [Macros](macros.md), [Derives](derives.md)                  |
| Close to the machine | [Layout in memory](layout.md), [Tasks](tasks.md), [Atomics](atomics.md),            |
|                      | [Assembly](asm.md), [Calling C](ffi.md)                                             |

Start with [variables](vars.md).
