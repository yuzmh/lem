# Decisions

Why Melo is as it is, with the measurements behind it. All numbers are from a Ryzen 5 5500 with 12
threads, Linux, and LLVM 23.1.7.

## The language

**Borrowing is inferred by default.** A body can change what its callers may do. An explicit
`#[borrow(a, b)]` sets the sources of a result for callers, and the body must stay within them.

**Checks stay in fast builds.** They are the definition of `+` and `a[i]`. `+%` is there for those
who want to wrap, and `#[no_panic]` for those who want a proof.

**Macros are functions.** They share the engine of `const fn`, so there is no second language to
learn, and none to write.

**Trees in macros, not types.** A macro that could ask for types would need an order in which types
become known. A derive writes calls, and the types are checked in what it made.

**Generators, and nothing more for tasks.** A task is a generator without values. An executor is a
matter of a library, and `async` would only be another word.

**`core` is a cask, and the compiler knows no name of it.** Attributes such as `#[op(add)]` say what
a declaration is for. So others can replace `core`, or write programs without it, and nothing about
operators, drops or loops is hidden in the compiler.

**`core` takes no memory, and `alloc` has an allocator that only the program replaces.** A path that
names `alloc` is enough to have it, and a missing allocator is one clear error.

**C is one more output, and no second way to build.** `-b c` is for computers without Melo, and for
the first step of Melo itself: the compiler as C has 10 MB, and GCC needs 20 seconds for it with
`-O1`. The compiler that comes out writes the same file again, and with `-O2` it needs 18 % more time
than the one of LLVM. The writer in `cask/gen/src/c.me` knows no passes and no cache. It relies on
GCC and Clang for what C does not say, such as sums that wrap.

**Products and sums of floats are rounded apart.** C may compute `a * b + c` with one rounding,
which gives other results on other processors. In Melo a program gives the same ones everywhere. It
is no loss: on a Zen 3, the one instruction for both makes a sum of products 30 % slower, a
polynomial 44 % and products of small matrices 25 %, for clang as well. LLVM still gets both as one
operation, `fmuladd`, as it finds better vectors so: `body` of our benchmarks needs 15 % less time.
Where the one instruction pays, as in `body` with `-a native`, there is `-s fuse=yes`.

**The library for C is linked, and little of it is used.** `alloc` takes `malloc`, and `core` prints
with `write`. All else is written in Melo, also the texts of floats and square roots, so results do
not depend on the system. `none` has no such library, and gets an allocator over a static.

**Vectors are arrays.** `Simd<T, N>` is a struct with an array in it, and no type of the compiler.
One statement of MIR, `lanes`, computes with whole arrays. LLVM reads each as a vector and leaves
out the memory between two of them, so all passes before it need to know nothing new. LLVM makes
vectors from simple loops alone, but not from sums of floats, whose order it must keep, nor from
searches: there, `Simd` was 9 times as fast. Lengths that are only known when a program runs, as in
SVE, would need a type that no struct can hold.

**Short vectors have a register.** An array of numbers with 16 bytes goes to a function in a vector
register. Longer ones are in memory, as their registers depend on the instructions that both
functions may use.

## The compiler

**One typed form, MIR.** A second one between the tree and MIR would only repeat the types. The walk
that checks also writes.

**No MLIR.** One language with one level of optimization gains nothing from it.

**LLVM and Z3 are loaded when they are needed.** Linked, they cost 6.5 ms and 3.3 ms at each start,
also for `melo check`. libgit2 follows the same rule.

**Threads share what the system gives.** Each took 2 MB at once, and most of it stayed empty. Now
they take parts of 128 KB from a common chunk. `melo check` for 1000 functions needs 22 MB in place
of 49, and a build 144 in place of 191, of which LLVM takes 110.

**A function is tidied when it is done.** Passes leave more than half of its places and nearly half
of its blocks without use. To give the rest new numbers makes the files of the standard casks 30 %
smaller, and costs no time that can be measured.

**Ranges are remembered until a fact changes.** The prover asked for the same ones so often that
they took half of the work of `melo check`. Now it needs a third less of all processors.

**Only `#[no_panic]` asks Z3.** It was also asked about conditions of calls and types. In the
standard casks it proved 7 of 4900, and none in 48 programs, but one question loads it, which takes
8 ms. That was a quarter of a small build with collections.

**LLVM is loaded while the program is checked**, on a thread of its own. This saves 7 ms of 48 for
1000 functions. If all units are in the cache then, nobody waits for it: `melo` ends at once.

**Z3 gets integers, not bit vectors.** A warm query takes 0.06 ms against 0.5 ms. Ranges prove that
a number fits before it is one.

**The cache knows a compiler by its version, and by the size and time of its files.** A number that
the linker makes of the program was only there for ELF, and to hash the program at each start would
take longer than a small build.

**No other programs.** Starting a linker or `git` takes time, and gives another version of it on
each computer. LLD, LLVM and libgit2 are libraries.

**Symbols are short, and not hashes.** A hash would be shorter still, but nobody could read it, and
two names could share one. In the tests of `core`, a symbol has 26 characters in the mean, and at
most 104. The names in full had 31 and 181. It takes no time that could be measured.

**No CMake.** A `Makefile` has the few steps to the first compiler, and after that, `melo build` builds
the compiler and, through `build.me`, its part in C++. The tests are functions in Melo that start
the compiler. They take 15 s in place of 45, as no test starts programs to copy files or to compare
texts.

**LTO is off for the compiler itself.** `-l full` made a check of it 0.5 % faster, 228.6 ms in place
of 229.7, and the build four times as long.

## Builds

**No passes of LLVM for `run` and `test`, and `O3` for `build`.** A program of 2000 functions and 44
000 lines is built in 106 ms with `-o dev`. Two cheap passes of LLVM and the level 1 of its code
generator made that 325 ms. The programs are slower for it, by 11 to 135 % in three of the
benchmarks, but they are run once and changed again. With `O2`,
`body` of the eight benchmarks takes 267 ms in place of 163, as its short loops keep their indices
and checks. The others are as fast with both. For the compiler itself, `O3` takes 1 % more time and
makes a program that is 2 % larger.

**No pass of `O3` is left out.** 18 kinds were left out of a build of the compiler, one after
another. Most save less than 1.5 %. `gvn` saves 4.5 %, but then the compiler needs 0.8 % more
instructions.

**32 functions in a unit.** For 1000 functions, of which ten call one another in a row, units of 16
to 48 take 0.67 s. Those of 32 to 96 take 0.73 s, and those of 16 to 256 take 0.90 s, as many
threads wait for the largest one. After a change of one function it is 0.13, 0.32 and 0.68 s.

**Functions are checked for loans only if they can borrow.** This and memory in large pages, maps
with one place for key and value, and hashes of words made a check 28 % faster.

**The passes after the loans run on all threads.** They are 42 % of the instructions of a check, and
each needs one function only. A check of 135 000 lines takes 117 ms in place of 143 ms. With one
thread, all is done for a function at once, as its memory is still in the cache then.

**Functions of the compiler are declared as text.** `cask/sem/src/native.me` has a line for
each, such as `__clz`, with its types as Melo. The compiler reads these lines like any other file,
so there is no second way to check a call. LLVM has an instruction or a function of its own for each
of them.

**No `fma` among them.** Processors without the instruction would need the library for math of C.

**What a function stores within one value counts, too.** A value can have a `&mut` to one variable
and a reference to another one, and a function can store the second through the first. So its caller
learns this like what it stores for its other parameters. A function cannot store a reference to a
parameter in this parameter itself, as nobody could move or change that value any more.

**Copies of small functions end after three calls.** Without an end, a chain of 2000 calls was
copied to all units, and an optimized build took 4.2 s instead of 1.5 s.

**One unit and no LTO for small programs.** The linker has nothing to add if LLVM saw all at once.
This needs 13 to 28 % fewer instructions for the benchmarks, and the programs are the same.

**No LTO unless somebody asks.** With thin LTO, LLVM did most of its work twice, and the second time
inside the linker, which needs 3 ms itself. Now units only get copies of small functions. In `max`,
the tests of `std` are built in 400 ms in place of 610, small programs up to 17 % sooner, and all
are as fast to 2 %. In `min`, a build takes a fifth less, for programs that are up to 10 % larger.

**Units get copies of functions with up to 8 statements, and of those with `#[inline]`.** LLVM
optimizes each copy again, which was a third of its work. With up to 30 statements, and `O3`, it
took 2.1 s for the compiler itself, and takes 1.45 s now. The compiler is 13 % smaller, and 1 to 2 %
slower. `#[cold]` functions are not copied, nor is what they call. Small modules share a unit of 12
functions or more, which saves another 6 %.

**A unit copies about 700 statements.** All others waited for the unit of a `main` that calls 100
functions, and the build took 770 ms in place of 610.

**Small functions are copied before LLVM sees them.** Left to LLVM alone, three programs with
collections run 2 to 16 % slower in `max`, and five programs 16 % slower in `dev`, where LLVM
copies nothing. A lower limit for `#[inline]` makes programs 2 % smaller and 1 to 5 % slower. The
proofs need the copies as well, to know what `len` does.

A function with checks may be twice as large as others and still be copied, as its callers often
know what proves them. This costs 5 % of the work of `melo check`, and builds take as long as
before.

**Addresses are not kept for a whole block.** LLVM joins equal ones itself. To do so before made no
program faster, and the code for LLVM 1 % smaller.

**Each pass has to pay.** Without `unpack`, the three programs run 3 % slower in `max`, and without
`move` 5 % in `dev`. In `max` they run 1 % faster without `move`, so it only runs in `dev` now.

**Generators end in MIR, and not in LLVM.** LLVM knows the state of a generator too late, and then
keeps one loop inside the other. Since Melo takes them apart itself, `filter` and `count` over a
slice need a quarter of the time, and a chain of `filter`, `map` and `sum` 40 % less. It costs no
time to build, as LLVM has less to do.

**Sums ask before their loop.** LLVM makes no vectors of a loop with a check in it. The sum of a
slice of `u32` in a `u64` takes 40 % of the time since the question stands before the loop, and that
of small numbers in a `u32` a fifth. This is as fast as `+%`, and builds take as long as before. It
is only done if 65536 turns are safe, as most loops have fewer.

**No order for the units, and no own settings for `malloc`.** To begin with the largest units, or to
ask the system for memory less often, made no build faster.

**No facts for LLVM in `dev`.** Ranges, alignments and promises of references are only read by
passes, and none run there. Leaving them out saves 3 % of a build.

**One address for each failed check.** It leads to the numbers of its text, and LLVM knows that
nobody sees what was written before. In `max`, 400 functions with nine checks each got 11 % smaller.

**Each cask has its own cache.** Six programs with `alloc` that share one compile 21 units in place
of 66 with `-o dev`, but that only saves 5 ms for each, and nothing with `-o max`. Copies of one
cask would gain, and for these it is enough to copy `out/.cache/`.

**The standard casks come from a file.** All that the compiler knows is in tables whose items name
each other by numbers, so it can be written down and put back. The system places the large tables
where they belong, and only copies the pages that change. The checked MIR of a function is read when
somebody needs it. For three programs with collections, `melo check` takes 4.2 to 5.0 ms in place of
5.2 to 6.0, and `melo build` 4.8 to 6.3 ms in place of 6.4 to 7.7. Without the functions in it, the
file saved half as much. The files for the system itself are made when `melo` is built, as the first
build of each cask took 45 ms longer without them. Their paths begin at the folder of the casks, so
they can be copied with it. Each has the hashes of the sources that it was made of. They need 20 MB.
Machine code does not come with them: it would save 2 ms for a program that only prints, and nothing
with `-o max`. Where a function does not work for a target, its file has none of them.

**A machine with registers for constants and macros.** The MIR of a function is translated once to a
list of short instructions. Before, each statement was looked at again each time. Constants and
macros run two to four times as fast, for about 500 lines more.

**The rest of the front end runs each time.** It takes about 1 ms for 1000 lines. Finding out what
could be left out would cost as much, and could be wrong.

## Casks

**A format of its own for `cask.melo`.** Version 0.1 used attributes in a file of Melo. That needed
quotes, brackets and a compiler to read it. Now each line is a key and a value, which any script can
read and write.

**Few sections in `cask.melo`.** `[cask]`, `[build]`, `[feat]` and `[work]` only sorted keys that no
two of them shared, so these stand at the top now. A profile or a target is a section with its own
name: only targets have a `/`, so nothing has to say which of them it is.

**One line for each cask in `cask.lock`.** Changes of it are easy to read and to merge.

**Four profiles.** Each says what a build is for: `raw`, `dev`, `min` or `max`. There was one more,
for this processor and with full LTO. That is a choice of its own, which `-a` and `-l` make.

## Targets

**A name is `os/arch-abi`.** The system decides most of the rest, so it comes first. The vendor in
the names of LLVM says nothing. One table in `cask/syn/src/target.me` has all facts about
processors, and another one those about systems.

**Features are not a part of the name.** They belong to one processor, and there are hundreds. LLVM
has the lists of them, so `-a list`, `-i list` and `has(...)` ask it, and Melo keeps none.

**A target can be there before Melo can link for it.** An object file is of use already, and other
tools can link it.

**The machine for constants uses the memory layout of the target.** So a constant for a processor
with 32 bits is the same as at run time. Its memory lies below 4 GB then, where addresses fit.

**128-bit divisions become instructions** where no library has them. So a program without a library
for C still links.
