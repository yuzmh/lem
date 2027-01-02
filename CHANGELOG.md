# Changes

## Not released

- The compiler builds with ThinLTO in `max`. The speed comparison uses a fresh directory
  for each check.

- On Windows, Melo stops LLVM workers before unloading the library after linking.

- `melo prune` removes unchanged build outputs for deleted targets and keeps checks, LTO files,
  custom output paths and files edited after the build.

The language is now called Melo, and was LEM before. The command is `melo`, sources end with `.me`,
a cask has the file `cask.melo`, variables begin with `MELO_`, and symbols with `_M`. Nothing reads
the old names.

### Compiler and editor

- The formatter and incremental checker keep token boundaries from the first read. Documentation
  and signature help use the tokens of the checked source.
- The object cache uses both halves of each key. Proof answers are sorted and stored together in
  one file per compiler in the cask cache.
- `melsp` reads cached proof answers and can reuse the last command line check for diagnostics.
  It accepts incremental edits in UTF-8 and UTF-16, ignores stale versions and reuses completions
  until the text changes. It also offers highlights, rename preparation and symbol search in the
  current cask.
- `Vec<T>` for `T: Copy` and `Str` have `replace_range` to replace a span in place.

### The language

- `#[borrow(a, b)]` declares the parameters a result can borrow from. Calls through an immutable
  local holding a single known function use its borrow information.
- Assigning to a nested call gives an error without crashing the compiler.
- Format strings accept method calls without arguments, such as `{a.len()}`.
- `Option` has `iter()` and ranges have `rev()`. With `std`, generators have `rev()` and borrowed
  text has `replace`. `std::csv` reads and writes CSV. Dates accept numeric offsets.
- `melo check -g` prints Markdown for public declarations. `-x list` lists each target once,
  avoiding simultaneous writes to the same file in the tests.
- `melsp` offers rename, signature help, document symbols, semantic tokens and import fixes.
  It reuses checked names and suggests methods from trait bounds on function parameters.

- `make install` no longer stops halfway, without the standard casks, while `melsp` runs.
- `melsp` completes what is typed: the members of a value behind `.`, what a type or a module has
  behind `::`, and else the names that the function sees.
- On Windows, what a program prints goes out as it is, without `\r` before each line end. `melo`
  finds casks and workspaces there, and `melo test` knows how a program that panics ends.
- `-g` no longer ends the compiler for some programs, and programs with a macro that declares one name
  with several types no longer crash with it.
- On Windows, `melo` no longer hangs at its end after it has linked.
- Texts have holes, as in `println!("{name}: {:>8.2}", price)`. `print!`, `fmt!`, `write!`,
  `panic!`, `assert!` and all alike read them while the program is compiled. Before, they wrote all
  arguments one behind the other. `core::form` has no `right`, `left`, `center`, `hex`, `bin` and
  `digits` any more, and `std` no `fixed`: a hole says all of it.
- `embed!("file")` is the text of a file beside the source, and `embed_bytes!` takes any file.
- `b'a'` is a byte, a `u8`.
- An index is any number without a sign up to 32 bits, or a `usize`. `s[a..b]` is a part of a text,
  in place of `sub`.
- `for` goes through an array itself, as in `for x in [a, b]`, and through all containers, as in
  `for (k, v) in &map`. `#[each]` says which function of a type it calls. `for i in 0..` has no end.
- `melsp` is a language server: mistakes while typing, types and comments, definitions, uses and
  formatting in any editor that speaks LSP.
- A cask can have a library and several programs, which `[bin]` names in `cask.melo`. `-k` also
  takes the name of a program.
- `File::output()` writes bytes to the output as they are.
- Arrays have `clone` and `map`.
- `Option` and `Result` have `is_some`, `is_none`, `is_ok`, `is_err` and `and_then`, which were
  `some`, `none`, `ok`, `err` and `then`.
- A function tells all its mistakes, and not only the first one. What only follows from one says
  nothing, and a mistake in what a macro of another cask made is shown where the program calls it.
- A closure in a variable gets its types from what calls or takes it, as in `let e = |x| x + 1;
  r.map_err(e)`.
- `forbid` takes `unsafe`, `asm`, `float`, `alloc`, `panic` and `recursion`. The last four look at
  all that a function calls. `enable` is for `f16`, `f80` and `f128`, which not all processors have.
  Both are attributes, and keys of `cask.melo`. `disable`, `deny(unused)` and `hot` are gone: use
  `forbid`, and `melo -w`.
- `#[vectorize]` and `#[unroll]` are gone. LLVM knows better, and [`Simd`](doc/cask/simd.md) is for
  the rest.
- `unsafe` is a word, as in `unsafe { }`, `unsafe f(x)`, `unsafe fn` and `unsafe impl`. It was the
  attribute `#[unsafe(mem, ffi, asm)]` before. There is one kind of unsafe code.
- An `impl` can be for one choice of a generic type, as `impl Pair<u8>` or `impl Show for Pair<u8>`.
- `dyn mut fn(u32)` is an object whose calls can change what it took, as in `Box<dyn mut fn()>`.
- `static mut` is a static that can be assigned. Each use needs `unsafe`.
- `#[thread]` before a `static mut` gives each thread one of its own.
- Generators have all functions of the trait `Iter`, as in `(0..9).map(f).sum()`, and `for` goes
  through `&mut g`. A trait with `op` can have functions with a body besides its own one.
- `&` of a macro, a block, an `if` or a `match` can become a reference to a part, as in
  `f(&text!("a"))` for a `&str`.
- The arguments of a call are read one after another, also those behind a reference, so
  `x.add(x.n)` and `f(g(r), &mut *r)` need no `let` before them. A `&mut` that is only read, as in
  `f(r.first(), sum(r))`, leaves room for other readers.
- A condition `self != 0` leaves a number for `None`, so an `Option` of such a type is smaller.
- `()` has `==`, a hash and the other traits of tuples.
- The name `simd` in `#[when(simd)]` tells whether the processor has vectors.
- A type that keeps its values behind raw bytes borrows what its arguments in `<>` borrow. Before,
  a reference in it could outlive its value.
- The trait `Send` tells what other threads can have. Each `static` has to have it.
- A function that calls itself borrows what it returns or stores, and no longer from all parameters.
- What comes out of a list of references, as with `pop`, no longer borrows the list.
- `a.0.1` is a part of a part, and `..=` works in slices and as a value.
- `fn f(x: impl Trait)` is short for `fn f<T: Trait>(x: T)`.
- A folder of a module can have its own items in `mod.me`, and macros of other files make their
  items before a `use` looks for them.
- A text is a pattern, as in `match word { "run" => 1, _ => 0 }`, and so is a constant of any type
  that has `==`.
- A pattern `Name::word { x }` for a struct `Name` is an error.
- An attribute as `#![name]` in a block that does not exist or has no meaning there is an error.
- `disable`, `deny(unused)` and `hot` are gone: use `forbid`, and `melo -w`.
- A condition of a trait can name parameters of the type `()`.
- A reference to a known value that becomes an object, as in `static X: &dyn Show = &Point { x: 1
  };`, lives as long as the program.
- What integers can do, such as `min` and `pow`, works for a type with a condition, and gives the
  integer without it.
- `Simd<T, N>` and `Mask<N>` in `core` compute with several numbers at once on each processor.
  Traits for `+%`, `-%` and `*%` are `AddWrap`, `SubWrap` and `MulWrap`.
- `__add`, `__eq`, `__shuffle`, `__sum` and others compute with arrays of numbers, `__min` and the
  like take them, too, and `__lanes` tells how many a register holds.
- Constants for many types, as in `impl List<T, N>`, are checked where they are defined. What only
  such functions use is no longer called unused, and a type with only a number can have functions
  with types of their own.
- `#[default]` marks the variant that `#[derive(Default)]` begins with, and an enum needs it for
  this. Macros ask with `x.has("default")` for attributes.
- Attributes of fields and variants are checked as all others.
- `test` and `bench` in a `when` are only true in the cask that is tested, and no longer in those
  that it needs.
- A number before `<<` has the type that is wanted, as in `let n: usize = 1 << BITS;` with a `u32`.
- Private constants of an `impl`, and private fields in a pattern `Pair(a, b)`, are private.
- What the condition of an `if` or `while` makes on its way ends before the block runs. So
  `if *lock.lock() == 1 { *lock.lock() = 2; }` no longer waits for itself.
- A pattern can have the same variant twice, as `(None, None)`.
- `i32::MIN % -1` in a constant is an error, as it ends a program that runs.

### The casks

- `std::pages` has files and large areas of zeros as memory, on Unix and Windows.
- `alloc::Bins` is a fast allocator with lists for each thread: `#[global] static MEMORY: Bins =
  Bins {};`.
- Slices have `rpos` and `count`, what has `Iter` has `pos`, `Option` has `ok_or_else`, and `Vec`
  has `push_all`.
- `json` writes texts six times as fast and reads them 1.5 times as fast. Integers are written 1.5
  times as fast. `Str::pop` and `Str::remove` take no memory any more.
- `Map` and `Set` compare 16 slots at once. In a table of 10000 numbers, `get` takes half the time.
- `alloc` has `Dict`, `Intern` with `Name`, `Pool` with `Id`, `Small` and `Table`.
- `Bits` has `below`, `from`, `join`, `meet`, `cut`, `meets`, `subset` and `next`.
- Searches in bytes, texts and numbers, and the check of UTF-8, take 32 bytes at once.
- Hashes need one product for 16 bytes. Those of lists of numbers go through their memory.
- `core::kind` has number types with rules, such as `Below<N>`, `Some32` and `Pow2`, and `Iter` has
  `find`.
- `Str`, `Vec`, `Box`, `Rc` and `Arc` compare with what is in them, as `name == "a"`, `v == [1, 2]`
  and `match &name { "a" => 1, _ => 2 }`. `same!(name, "a")` needs no `&*` any more.
- `file::replace` writes a file in one step, and `file::touch` makes it new. `env::own` is the path
  of the program itself.
- [`os::dll`](doc/cask/os.md) loads a library while the program runs, and finds functions in it.
- The calls of the system are a cask of their own, [`os`](doc/cask/os.md), in place of
  `std::sys`. It is the only cask that calls C. `std::Error` is `os::Error`, and `env::exit` is
  `proc::exit`, `term::color` is `term::style`, and `Lock`, `Once` and `Channel` are in
  [`std::sync`](doc/cask/sync.md).
- `std` has files, folders, arguments, other programs, time, random numbers, the network, math and
  [threads](doc/cask/thread.md). A part that no program names is not read.
- [`io::Stream`](doc/cask/io.md) is what files, connections and `Buffered` have in common, with
  `line`, `rest`, `put` and `io::copy`.
- `file::lines`, `file::append`, `link`, `symlink` and `set_readonly`; `path::parts` and
  `with_ext`; `proc::pipeline` and `proc::id`; `Span`, `Timer`, `Date::add_days` and `format`;
  `Rand::chance`, `normal` and `weighted`; `term::style` and the cursor; `RwLock`, `Barrier`,
  `Channel::bounded` and `try_recv`.
- `alloc` has [`Arc`](doc/cask/heap.md#arc), `Weak`, the ordered map
  [`Tree`](doc/cask/maps.md#tree), [`Priority`](doc/cask/deque.md#priority) and `Bits`; `Vec` has
  `drain`, `splice`, `append`, `resize` and `dedup_by`, `Str` changes and replaces, `Map`, `Set` and
  `Deque` have more, and `str` has `rfind` and `rcut`.
- `std` also works on Windows and, without other programs, on WASI. Paths are UTF-8 everywhere.
- `File` keeps its own buffer, which reads and writes lines and small parts faster.
  `File::input()` is the standard input.
- `std::file` has `copy`, `info` and `temp`. `std::dir` makes, walks and removes folders, and
  `std::path` takes paths apart. `file::folder` and `file::list` are `dir::make` and `dir::list`.
- `std::env` has `set`, `vars` and `home`. `Cmd` has `dir`, `env`, `input`, `errors`, `start` and
  `become`, and `std::thread` has `deep` for functions that call themselves very often.
- `std::thread` works on all systems, and [`std::sync`](doc/cask/sync.md) has `Lock`, `Once` and
  `Channel`.
- [`std::net`](doc/cask/net.md) works on all systems with sockets, and has `Udp`, time limits,
  `lookup` and the address of the other side.
- `std::time` has [dates in UTC](doc/cask/time.md) with ISO 8601, and `std::term` the
  [terminal](doc/cask/term.md): whether there is one, its size and colors.
- `input()` reads a line, and `Rand` has `range` and `pick`.
- `Box::leak` and `Box::own`; `into()` of a `Box` of a reference no longer fails.
- What a `let` makes on its way ends with the statement, unless a name can refer to it. So
  `let n = *lock.lock();` gives the lock back.
- `json` reads and writes JSON.
- `core::form` has columns, `hex` and `bin`, and `std::fixed` a number of digits.
- `format!` is `fmt!`, and the functions of `core::iter` are those of the trait `Iter`.
- Floats are written without a library for C, and lists have `iter()`.

### The tools

- `melo build -b c` writes a program as [one file in C](doc/tool/c.md), which GCC and Clang build
  without Melo and LLVM. `melo test -b KIND` makes the program of the tests and does not run it.
- `melo build` gives fewer copies of functions to LLVM, and so takes less time. Small functions that
  other modules call often are worth an `#[inline]`.
- The compiler is written in Melo, as a workspace of five casks in `cask/`, and builds itself.
- `make` builds it where there is none yet, and `make install` installs it. CMake, Ninja and Python
  are not needed any more.
- A folder `out` belongs to no workspace around it.
- A call through `&dyn Trait` of a function with `&self` no longer borrows its arguments for longer
  than the call. In turn, a type that keeps a reference behind `&self` cannot be a `dyn Trait`.
- With `todo!()` in a function, its result borrows all parameters that it could, so that callers
  stay right when the rest is written. `todo!("text")` says what is missing.
- `melo check` looks at all casks of a workspace at once, and only says the same again if nothing
  has changed. A build also says its warnings again.
- After a change in the body of a function, `melo check` only checks that one, if it means nothing
  for others.
- `melo test` and `melo bench` do not run again what was good if nothing has changed, and show
  `kept`. `-y` runs it anyway.
- `melo build` no longer checks and builds a library by itself that another cask of the workspace
  needs. `-k` still does.
- `melo build` says for each cask whether it compiles it (`ok`) or has it already (`kept`), as
  `melo test` does for tests.
- `melo bench` shows the time in the middle of its rounds, and `±` for how far they are apart, in
  place of `+ %` for the shortest to the longest.
- `melo fmt` without a file leaves data of tests as it is if it is no Melo, in folders in `test/`.
- A cask of a workspace only sees those that it names under `[dep]`.
- A new file in `src/` is noticed by the next command.
- `melo test` keeps no memory of programs that crash, so tests that have to panic are much faster.
- Tests find the path of the compiler in the variable `MELO`.
- Borrows aside, functions are checked on all threads.
- A program is compiled again when a field inside another struct has moved. The cache missed this if
  the size stayed the same.
- A cask can have a program [`build.me`](doc/ref/build.md), which runs before it is built: to run
  commands, make sources, or name libraries.
- `melo fmt` writes sources in the usual form, and `melo install` builds a program for all folders.
- What a cask has in its own folder comes before a module of `std` with the same name.
- `-p` can name a pipe or a terminal, as in `melo build -b asm -p /dev/stdout | melo -d`.
- The cache is in `out/.cache/`, and a cask has no hidden folder of its own any more. Standard casks
  from the net go to `~/.melo`.
- The compiler runs on macOS, Windows with MinGW and FreeBSD, and no longer only on Linux. It is
  made for musl, NetBSD and OpenBSD too, where nobody has tried it. It links programs for its own
  system with the SDK of macOS and the libraries of MinGW.
- A proof that needs Z3 says where it is when this library cannot be loaded, and no longer that it
  cannot be proven.
- Programs in `dev` are faster, as they read what they know from memory only once, and structs and
  enums that nobody needs as a whole are taken apart.
- `cask.melo` is simpler. What was in `[cask]`, `[build]`, `[feat]` and `[work]` stands at the top,
  without a section, and `[profile max]` is `[max]`, as `[target linux/aarch64]` is
  `[linux/aarch64]`. The old sections are errors.
- No profile uses LTO by itself. Most programs are built sooner, those with many units by a third.
  They are as fast in `max`, and up to 10 % larger in `min`. `-l thin` or `lto = thin` turns it on.
- A cask can have the name of a module in the standard ones, such as `unix`. Its tests failed then.
- `melo check` is faster, as it leaves out what only makes better programs.
- Builds take about 6 % less time, without passes and copies that did not pay.
- More checks are proven and cost nothing: in binary searches, partitions, filters, steps of several
  elements, tables with `a[y * w + x]`, and slices such as `a[at..at + 8]`. A quicksort is 29 %
  faster in `dev`.
- `-s fuse=yes` rounds `a * b + c` of floats once where the processor can.
- Programs in `max` with products and sums of floats are up to 15 % faster, with the same results.
- Chains such as `a.iter().filter(f).count()` are as fast as loops written by hand, up to four times
  faster than before.
- `melo check` needs less than half of the memory for larger programs, as 22 MB in place of 49 for
  1000 functions, and is 15 % faster there. Builds need 47 MB less.
- LLVM is loaded while the program is checked. Builds of 1000 functions take 15 % less time.
- Only `#[no_panic]` asks Z3. In all tests, it had proven 7 of 4900 other conditions that the
  compiler did not prove itself, and loading it took 8 ms. What it does not prove is still checked
  when the program runs.
- `melo check` and builds use the same form of the standard casks, so they find the same.
- Constants and macros run two to four times as fast, and functions in them can call one another as
  deeply as 64 MB of memory allow.
- A value that would contain itself, as after `v.push(v)` with `let mut v = Vec::new()`, is an
  error, and no longer ends the compiler.
- `min` and `max` no longer fail for a `match` whose comparisons are used again, and no profile
  fails for `x = x` in some loops.

## 0.1.0

The first version. [What Melo does not do yet](doc/limits.md) lists what is missing.

### The language

- Numbers, structs, enums, slices, modules, generics, and `const fn`.
- [Ownership](doc/tour/returns.md) without lifetimes: the compiler finds what a function borrows,
  returns and stores.
- [Traits](doc/tour/traits.md) with parameters, types and constants, for all operators, and as
  objects: `&dyn Trait`, `Box<dyn Trait>` and `Box<dyn fn(u32) -> u32>`.
- [Closures and functions](doc/tour/closures.md) as values, and `-> impl Trait`.
- [Patterns](doc/tour/match.md) in `match`, `let ... else`, conditions and parameters, also for
  lists, as `[first, .., last]`.
- [`Option`, `Result` and `?`](doc/tour/errors.md).
- [Generators](doc/tour/iter.md) with `yield` and `yield each`. [Tasks](doc/tour/tasks.md) are made
  of them.
- [Macros](doc/tour/macros.md) for expressions, items, attributes and derives, in one system.
- `let mut v = Vec::new();` gets its type from any later use.

### Safety

- [Conditions](doc/tour/contracts.md): refinements such as `u8 where self <= 100`, `#[pre]`,
  `#[post]`, `#[inv]` and `assert!`. What nobody can prove is checked while the program runs.
- Overflows and indices are checked in all builds; `+%`, `-%` and `*%` wrap.
- [Effects](doc/tour/effects.md): `#[pure]`, `#[no_alloc]` and `#[no_panic]` are proofs.
- [Unsafe code](doc/tour/unsafe.md) is allowed where it stands, and nowhere around it.
- [Features](doc/tour/features.md) turn parts of the language on or off for a scope.

### Close to the machine

- Functions, variables and callbacks of [C](doc/tour/ffi.md), and `#[expose]` for others.
- `Atomic<T>` with all orders, `asm!`, and `__peek` and `__poke` for the memory of a device.
- [Functions of the compiler](doc/ref/native.md), such as `__clz`, `__size` and `__sqrt`.
- `#[when(...)]` for code that depends on the target, the profile or a value from the command line.
- [Attributes](doc/ref/attr.md) for layout, speed, linking and warnings. The fields of a struct are
  in the order with the least padding, unless it has `#[repr(c)]`.

### The casks

- [`core`](doc/cask/core.md) is what the language needs, and
  [can be replaced](doc/cask/owncore.md).
- [`std`](doc/cask/std.md), for targets with a library for C: printing, floats as texts, and the
  lines of a text.
- [`alloc`](doc/cask/index.md): `Vec`, `Str`, `Map`, `Set`, `Deque`, `Box`, `Rc` and `Arena`. A
  program can choose what gives it memory.

### The tool

- `melo new`, `add`, `build`, `run`, `check`, `test`, `bench`, `update`, `clean` and `prune`.
- [Casks](doc/tool/cask.md) with `cask.melo`, dependencies from Git with exact versions in
  `cask.lock`, and workspaces.
- The [profiles](doc/tool/prof.md) `raw`, `dev`, `min` and `max`, and LTO, thin or full.
- [Targets](doc/tool/target.md) for the processors of LLVM, named as `linux/aarch64-musl`. `-s` has
  thirty settings for the code, LLVM and the linker.
- A [cache](doc/tool/cache.md) for objects and proofs. It has an end at 1 GB, makes damaged files
  again, and can be copied to another computer.
- `melo check -p` writes why moves and borrows are right, and a [checker proven in
  Lean](doc/how/proof.md) reads it again.
- Information for [debuggers](doc/tool/debug.md), short [symbols](doc/how/sym.md), and `melo -d` to
  read them.
