# Changes

## Not released

This will be version 0.2.0.

**Added**

- Functions as values, with the type `fn(A) -> B`, and closures.
- Trait objects: `&dyn Trait`, `&mut dyn Trait` and `Box<dyn Trait>`, also of functions, as in
  `Box<dyn fn(u32) -> u32>`.
- `-> impl Trait` and `-> impl fn(u32) -> u32`, so a function can return a closure.
- Traits with parameters, types and constants, traits that need others, `where`, and constants in an
  `impl`.
- `?` makes another type of errors with the trait `From`.
- `let mut v = Vec::new();` gets its type from any later use, as from `v.push(1u32)`, and a closure
  that of its parameters also from its body.
- Operators read numbers through references: `x % 4` for an `x: &u32`.
- `(a, b) = (b, a)` sets several places at once. Before, it was accepted and did nothing, as was
  `5 = 6`, which is an error now.
- References in containers, such as `Vec<&T>`: a function may store what it gets.
- Generators, with `gen<T>`, `yield` and `yield each`. Tasks are made of them. The bound `G: gen<T>`
  takes all that `for` can go through.
- Patterns for lists, as `[first, .., last]` and `[x, rest @ ..]`, names for a whole value, as
  `n @ 1..5`, ranges without an end, and names in patterns with `|`.
- An arm with a condition can move its value: `Some(v) if v.len() > 3 => v`. Patterns can also move
  the elements of an array.
- Patterns as parameters: `fn area(Size { w, h }: Size)`.
- `let ... else`, and `let` in conditions with `&&`.
- Labels for loops and blocks: `'a: loop`, `break 'a x`, `continue 'a`.
- `Point { x: 1, ..p }`, items in functions, and a `main` that returns a `Result`.
- Texts without escapes, as `r"a\b"`, and `\` at the end of a line.
- Traits for all operators, also for `+=`, `a[i]` and `*a`, and the operator `<=>`. `+%=`, `-%=` and
  `*%=` wrap.
- `atomic<T>` with all orders, and `asm!`, also with registers that the compiler chooses.
- Macros for items, attributes and derives. `quote` takes `${ ... }`, and a macro can look into an
  item. Patterns can be arguments.
- The [cask `core`](doc/lang/core.md), which is always there, with texts, numbers and slices.
  Attributes tell the compiler what its items are for, so it can be replaced.
- The [cask `std`](doc/lang/std.md), for targets with a library for C: the terminal, floats as
  texts, sorting, and texts in parts. `core` is only what the language needs.
- The [cask `alloc`](doc/lang/alloc.md), with `Vec`, `String`, `Box`, `Rc` and `Arena`. It uses
  `malloc`, or a `Heap` without a system, and a program can replace either.
- Constants that cannot be copied can fill an array: `[ZERO; 4]`.
- `p.peek()` and `p.poke(x)` read and write the memory of a device, and LLVM leaves none out.
- `%` of floats needs no library for C. A function with `#[rem]` in `core` does it.
- `panic!("why")` and `assert!(x, "why")`, and a function with `#[panic]` that says what a failed
  check does.
- Variables of C, with `static` in `extern "C"`.
- A total of a loop over a slice or a range has no check if it cannot get too large.
- The documentation is made for Read the Docs, with colors for LEM.
- [Workspaces](doc/tool/cask.md#workspaces): several casks with one cache, one `cask.lock` and
  common settings. `-k` chooses one of them.
- [Targets](doc/tool/target.md) for all processors of LLVM, named as `linux/aarch64-musl`, with
  `-x`, `-r`, `-e` and `-x list`. `-a`, `-i`, `-u` and `-s` say more of the machine, and `list` as
  their value shows what there is.
- `#[when(...)]` for code that depends on the target, the profile or a value from the command line.
- Attributes for layout, speed, linking and warnings. [Attributes](doc/lang/attr.md) has all.
- `use a::{self, b, c::{d, e as f}}`, also with `pub`.
- Parts of slices without an end: `a[..2]`, `a[1..]` and `a[..]`.
- `Option<&T>` and `Option<fn(T)>` in functions of C, where `None` is null.
- Errors in generic functions that nobody uses.
- Dependencies from Git, with exact versions in `cask.lock`.
- Libraries, object files and text as results, with `-b`.
- Information for debuggers, with `-g`.
- LTO, thin or full.
- `lem prune` removes from the cache what no program needs any more. The cache has an end at 1 GB,
  makes damaged files again, and can be copied to another computer.
- The command `update`, `lem bench` for measurements, and the folders `test/` and `bench/`. `-h`
  explains each command, and `-v` tells the version.
- A field can be moved out of a variable, as in `let t = page.title;`.
- `let [a, rest @ ..] = all` also names the rest of an array that it takes.

**Changed**

- `cask.lem` replaces `lem.em`. It has sections with lines `key = value`, and no code.
- Profiles are `raw`, `dev`, `min` and `max`. `-o max` replaces `-r`, and is the default of
  `lem build`, with `O3` in place of `O2`.
- The path of the result is `-p` in place of `-o`. `-b llvm` replaces `-l`, and `-m` is a flag of
  `lem check`.
- [Symbols](doc/how/sym.md) are short, such as `_L5twice`, and `lem -d` reads them.
- `#[expose]` replaces `#[export]`.
- `#[inline(never)]` replaces `#[noinline]`, and `#[inline(always)]` is new.
- `lem new .` replaces `lem init`.
- Programs are in `out/`, and the cache is in the hidden folder `.lem/`. Both were in `build/`.
- `run` and `test` use no passes of LLVM.
- The fields of a struct are in the order with the least padding, unless it has `#[repr(c)]`.
- A result that nobody uses ends with its statement, and not with the block.

**Fixed**

- These were accepted: two parameters, types in `<>` or names of a pattern that are the same,
  `x::<u8>` for a variable, bounds that are no traits, conditions with unknown names, functions with
  `#[test]` that have parameters, ranges as patterns with nothing in them, and two exposed functions
  with one name.
- What is borrowed through a `&mut &mut T` could change behind the first reference.
- An invariant that calls a function with `self`, as `#[inv(self.isfine())]`, was not checked when a
  field changed.
- The names of an `if let` could be read in its `else`, where they have no value.
- A loop can go along a list with `&mut`, as in `at = &mut **next`.

## 0.1.0

**Added**

- The language: numbers, structs, enums, patterns, slices, functions and values in `<>`, traits,
  modules, ownership without lifetimes, refinements, contracts, constants, and macros for
  expressions.
- The command `lem`, with casks, tests and a cache for objects and proofs.
