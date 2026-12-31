# Changes

## Not released

- The documentation is new: a [tour](doc/tour/index.md) in small steps, pages for the standard
  casks, a [cookbook](doc/cook/index.md), a [reference](doc/ref/index.md), and an honest [list of
  what is missing](doc/limits.md).

## 0.1.0

The first version.

**The language**

- Numbers, structs, enums, patterns, slices and modules, and ownership without lifetimes: the
  compiler finds what a function borrows, returns and stores.
- [Conditions](doc/tour/contracts.md): refinements such as `u8 where self <= 100`, `#[pre]`,
  `#[post]`, `#[inv]` and `assert!`. What nobody can prove is checked while the program runs.
- [Effects and unsafe](doc/tour/effects.md): `#[pure]`, `#[no_alloc]` and `#[no_panic]` are proofs,
  and `#[unsafe(mem, ffi, asm)]` allows one thing at a time.
- [Functions](doc/tour/closures.md) as values, closures, `-> impl Trait`, and patterns as
  parameters.
- [Traits](doc/tour/traits.md) with parameters, types and constants, for all operators, and as
  objects: `&dyn Trait`, `Box<dyn Trait>` and `Box<dyn fn(u32) -> u32>`.
- `let mut v = Vec::new();` gets its type from any later use.
- [Patterns](doc/tour/match.md) for lists, as `[first, .., last]`, with names for a part, as `n @
  1..5` and `rest @ ..`, with conditions, in `let ... else`, and in conditions with `&&`.
- `(a, b) = (b, a)`, `Point { x: 1, ..p }`, `let t = page.title;`, labels for loops and blocks, and
  `+%=`, `-%=` and `*%=`, which wrap.
- [Generators](doc/tour/iter.md) with `yield` and `yield each`, whose result is an `impl Iter<T>`.
  Tasks are made of them.
- `Atomic<T>` with all orders and `Range<T>`, both structs of `core`; `asm!`, and `__peek` and
  `__poke` for the memory of a device.
- [Functions of the compiler](doc/ref/native.md), such as `__clz`, `__size` and `__sqrt`, which are
  there without a cask.
- [Macros](doc/tour/macros.md) for expressions, items, attributes and derives, in one system.
- `#[when(...)]` for code that depends on the target, the profile or a value from the command line.
- [Attributes](doc/ref/attr.md) for layout, speed, linking and warnings. The fields of a struct are
  in the order with the least padding, unless it has `#[repr(c)]`.
- Functions, variables and callbacks of [C](doc/tour/ffi.md), and `#[expose]` for others.

**The casks**

- [`core`](doc/cask/owncore.md) is what the language needs, and can be replaced: attributes tell the
  compiler what its items are for.
- [`std`](doc/cask/std.md) is for targets with a library for C: the terminal, floats as texts, and
  the lines of a text.
- [`alloc`](doc/cask/index.md) has `Vec`, `Str`, `Map`, `Set`, `Deque`, `Box`, `Rc` and `Arena`.
  A program can choose what gives it memory.

**The tool**

- `lem new`, `add`, `build`, `run`, `check`, `test`, `bench`, `update`, `clean` and `prune`.
- [Casks](doc/tool/cask.md) with `cask.lem`, dependencies from Git with exact versions in
  `cask.lock`, and workspaces.
- The [profiles](doc/tool/prof.md) `raw`, `dev`, `min` and `max`, and LTO, thin or full.
- [Targets](doc/tool/target.md) for all processors of LLVM, named as `linux/aarch64-musl`. `-s` has
  thirty settings for the code, LLVM and the linker.
- A [cache](doc/tool/cache.md) for objects and proofs. It has an end at 1 GB, makes damaged files
  again, and can be copied to another computer.
- Information for [debuggers](doc/tool/debug.md), and [symbols](doc/how/sym.md) that are short.
