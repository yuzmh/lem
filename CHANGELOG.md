# Changes

## Not released

This will be version 0.2.0.

**Added**

- Functions as values, with the type `fn(A) -> B`, and closures.
- Trait objects: `&dyn Trait` and `&mut dyn Trait`.
- References in containers, such as `Vec<&T>`: a function may store what it gets.
- Generators, with `gen<T>`, `yield` and `yield each`. Tasks are made of them.
- `simd<T, N>`, `atomic<T>` with all orders, `fence`, and `asm!`.
- Macros for items, attributes and derives. `quote` takes `${ ... }`, and a macro can look into an
  item.
- The module `core`, which is always there: `Option`, `Result`, `Ordering`, and traits with derives.
- `#[when(...)]` for code that depends on the system, the processor or a value from the command
  line.
- Attributes for layout, speed, linking and warnings. [Attributes](doc/language/attributes.md) has
  all.
- Errors in generic functions that nobody uses.
- `use a::{self, b, c::{d, e as f}}`, also with `pub`.
- Dependencies from Git, with exact versions in `cask.lock`.
- Libraries, object files and text as results, with `-b`.
- Information for debuggers, with `-g`.
- LTO, thin or full.
- The commands `bench`, `update`, `tree`, `version` and `help`.

**Changed**

- `cask.lem` replaces `lem.em`. It has lines `key = value`, and no code.
- Profiles have the names of Odin: `none`, `min`, `size`, `fast` and `max`. `-o:fast`
  replaces `-r`, and is the default of `lem build`, with `O3` in place of `O2`.
- The path of the result is `-p` in place of `-o`. `-b:mir` and `-b:llvm` replace `-m` and `-l`.
- Programs are in `out/`, and the cache is in the hidden folder `.lem/`. Both were in `build/`.
- The fields of a struct are in the order with the least padding, unless it has `#[repr(c)]`.

## 0.1.0

**Added**

- The language: numbers, structs, enums, patterns, slices, functions and values in `<>`, traits,
  modules, ownership without lifetimes, refinements, contracts, constants, and macros for
  expressions.
- The command `lem`, with packages, tests and a cache for objects and proofs.
