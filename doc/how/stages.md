# From source to a program

A program passes through these stages. The _front end_ is all before LLVM. The
[cache](../tool/cache.md) keeps the results of checks and proofs as well as object files.
The formatter and incremental checker collect token ends while the lexer reads the source.

```text
file.me
  -> tokens
  -> tree          the structure of the source
  -> MIR           simple statements in a graph of blocks, with types
  -> checked MIR   drops are placed, borrows are right, conditions proven
  -> smaller MIR   the passes of Melo
  -> units         groups of functions, each with a key
  -> LLVM          machine code, or a file from the cache
  -> LLD           a program
```

This page follows one function through all of them:

```rust
#[pre(n <= a.len())]
fn total(a: &[u32], n: usize) -> u64 {
    let mut sum = 0u64;

    for i in 0..n {
        sum += a[i] as u64;
    }

    sum
}

#[test]
fn works() {
    assert!(total(&[1, 2, 3], 2) == 3);
}
```

`melo check -m FILE` prints the MIR, and [Debugging](../tool/debug.md#look-at-the-code) has the
commands for the other stages.

## 1. Tokens and trees

Lexer and parser are written by hand. It never looks at more than two
tokens. The bodies of generic
functions and macros are only parsed at first. The bodies of functions in other casks are not even
that: the lexer looks for their end, and the parser comes when somebody calls them.

The names that the compiler knows, such as `self` and `inline`, are the first in the table of names
and have fixed numbers. So the compiler never compares texts to find one.

## 2. Names, types and MIR

One walk over the tree checks the types of a function and writes its MIR. There is no typed tree
between them. In MIR, all is simple:

- A statement does one thing: an operation, a call, a borrow, a check, a drop.
- `for`, `match`, `?` and `&&` are blocks and jumps.
- `sum += a[i]` has two checks as statements of their own, for the index and for the overflow.

Where a value says too little for a type, as `Vec::new()` does, the walk begins again as a trial. It
leaves out what fails, keeps no code, and only learns types from the rest. Then comes the real walk,
which knows them. So only such functions take longer, and the walk itself needs no second way to
find types.

Attributes with `when` are looked at before that, so what they leave out never gets here. A generic
function goes through this once for its definition, as far as its types are known, and again for
each set of types.

Constants and macros need functions to run now. A machine in the compiler does this. It translates
the MIR of a function to instructions with registers once, and its calls need no stack. It has
all checks of the program, no pointers and no input. So it is safe, and gives the same result each
time. The tree that a macro returns goes back to the start of this stage.

## 3. Owners and borrows

Two questions are asked at each statement:

- **Which variables have a value?** The analysis follows all ways forward. A drop becomes nothing, a
  call, or a call with a flag, if it depends on the way that the program took.
- **What is borrowed?** Each `&` makes a _loan_ of a place. The set of loans of each reference is
  followed, and an access is an error if one of them forbids it and its reference is still read
  later.

The loans of parameters that reach the result, or something behind a `&mut`, are the summary for the
callers. Functions that call one another begin with a summary that does nothing, and are followed
again until none of them does more than its summary says.

Generators are changed to state machines here, when it is known which variables live across a
`yield`.

## 4. Conditions

MIR gets into SSA form: each value is set once. Then the prover walks the graph so that each block
comes after those that dominate it. It keeps the facts that hold there: branches, checks that did
not fail, and conditions of parameters. For `total`, these are

```text
n <= a.len()     from pre
i < n            from the loop
```

so `i < a.len()` follows, and the check of the index goes away.

For the numbers that change in a loop, the prover tries relations such as `n <= i` at its start. One
holds if it does when the loop begins, and if one turn keeps it. Then it is a fact like all others.

A sum may fit only if the loop has few turns. With `-o max`, the prover then computes how many are
safe, and adds a comparison before the loop. LLVM makes two loops of it: one without the check,
which can use vectors, and one with it. So the program still ends at the same element.

What memory holds, such as `self.len`, is a value as well: `gvn` runs before the proofs and keeps a
short list of it. A write takes out what it could change, and a call takes out nearly all.

A condition is tried with ranges, then with chains of facts, and in `#[no_panic]` with Z3. Its limit
is in its own steps, so that the answer does not depend on the computer. Answers are kept in the
cache.

The effects of functions, such as `pure`, are found in the same way for all: from the statements,
and then through the calls until nothing changes.

## 5. Passes

The passes on MIR make it smaller before LLVM sees it. They pay twice: less code for LLVM, and
better programs without LLVM. They only remove, join and move what is there, and never what a
program can notice:

| Pass     | What it does                                               |
| -------- | ---------------------------------------------------------- |
| `cfg`    | joins blocks, and leaves out choices whose answer is known |
| `move`   | builds a struct where it goes, and not elsewhere first     |
| `ssa`    | sets each value only once                                  |
| `gvn`    | finds what was computed, or read from memory, already      |
| `unpack` | takes structs and enums apart that nobody needs as a whole |
| `dce`    | removes what nobody reads                                  |
| `inline` | copies small functions into their callers                  |
| `yield`  | makes generators into state machines                       |

A generator starts as a struct with a number that says where to go on. A function that takes one or
makes one is copied into its caller, `unpack` puts all parts into locals, and `cfg` leaves out the
questions for that number. So `a.iter().filter(f).count()` is the loop that one would write by hand,
also for the proofs, which come after this.

`move` only runs in `dev`: in `min` and `max`, LLVM makes programs without it that are as fast.

`move`, `unpack` and `dce` only make better programs. They come after the proofs, so that each
profile proves the same, and `melo check` leaves them out. If they find something, `ssa` and `gvn`
run once more.

Once its loans are checked, a function needs nothing more of the others. So `ssa`, the proofs and
what follows run on all threads. An error waits until all are done, and errors come in the order of
the functions, whichever thread was first.

## 6. Units and keys

The functions of a module are divided into units of about 32, by a hash of their names. So a
function stays in its unit when others come and go. Modules with fewer than 12 share one. A unit
gets copies of functions of other units if they are tiny or have `#[inline]`, at most three calls
deep and about 700 statements. A program of up to 48 functions is one unit in `min` and `max`.

The key of a unit is a hash of its MIR, of the flags, and of `melo` and LLVM themselves. If [the
cache](../tool/cache.md) has a file with this name, the unit is done.

## 7. Machine code

The rest is LLVM, with one thread for each unit. With `-l thin` or `-l full`, units become bitcode
first, and are optimized together when they are linked. Melo tells it what references
promise: that nothing else reaches the memory behind a `&mut`, and that nobody writes behind a `&`.
It also hears what the proofs know of numbers: that a sum fits, or that a value is not below zero.
The [profile](../tool/prof.md) chooses the passes, and whether units are optimized together.

LLD links the units, with the library for C if the target has one. It is a library as well, so no
other program is started.

### Measuring the cost of lowering

To see what the back end gives LLVM before its optimization passes, build the compiler in
`dev`. Compare two isolated passes on that same input with LLVM 23. Each command reads the
original file.

```sh
out/max/melo build -o dev -k melo -b llvm -p out/dev.ll
opt -passes=mem2reg -S out/dev.ll -o out/promoted.ll
opt -passes=sroa -S out/dev.ll -o out/split.ll
```

On Linux x86-64, for 3,294 function definitions, we counted these instructions with LLVM 23.1.7.

| IR                         | alloca | load   | store  | memcpy calls |
| -------------------------- | ------ | ------ | ------ | ------------ |
| Melo, before LLVM passes   | 14,265 | 56,803 | 37,074 | 4,618        |
| Promote locals to SSA      | 11,640 | 52,799 | 33,567 | 4,618        |
| Split aggregates with SROA | 6,186  | 38,327 | 19,648 | 3,138        |

Three experiments would help decide what to change in the emitter.

1. Start with small locals. Of 7,091 byte arrays of size 1, 8 or 16 on the stack, only 509
   remain after SROA. In `opt/src/unpack.me`, `unpack` updates `is_borrowed` but reports a
   change only if the number of locals grew. Count scalars that lost their last address use
   without adding locals. Try rerunning SSA numbering only for affected functions in
   `opt/src/lib.me`. Keep storage whenever an address can still be observed.
2. Trace the arguments of calls in `llvm/cpp/stmt.cc` and `setlocals` in `llvm/cpp/func.cc`.
   A small struct can arrive in registers, go to memory and immediately come out in parts.
   Try keeping those parts in SSA until a use needs an address. Preserve the target ABI,
   alignment, padding and the debug view of the value.
3. For lowering time, measure the first walk over statements in `define` in `func.cc`.
   It only finds locals that need storage. Try creating their slots on first use in builds
   without debug information. Keep allocas in the entry block and after any PHIs.

Measure lowering, LLVM passes and linking separately. Compare wall time and peak memory on
alternating builds with empty caches, then run the benchmarks. A smaller IR alone says little
about build time. The optimized pipeline already runs SROA.

## Data

One process compiles one program, so its tables are global. They are reserved once and never move,
and memory is only taken where they are used. A tree, a type or a function is a number in a table,
and 0 is none. This is half as large as pointers, and can be written to a file as it is.

All that lives as long as the process is never freed. What lives shorter is in arenas.

## Errors

An error leaves the function in work, and the next one goes on. So there is at most one error for
each function, and none follows from another.

## Source

| Place         | What it has                                                          |
| ------------- | -------------------------------------------------------------------- |
| `cask/syn/`   | tokens, trees, the usual form of a source, and errors and targets    |
| `cask/sem/`   | what a program means, from names to MIR, and the interpreter         |
| `cask/prove/` | which checks can never fail: ranges, chains of facts and Z3          |
| `cask/opt/`   | passes over the MIR                                                  |
| `cask/check/` | borrows, moves, effects, and what is kept of a check                 |
| `cask/llvm/`  | in `cpp/` what calls LLVM and LLD, and the arguments of the linker   |
| `cask/gen/`   | units, the cache, and the C backend                                  |
| `cask/melo/`  | the commands, and the casks that they build                          |
| `cask/lsp/`   | `melsp`, which answers [editors](../tool/editor.md)                  |
| `Makefile`    | builds the first compiler, from a file in C that an older Melo wrote |
| `std/`        | the [standard casks](../cask/index.md)                               |

Each cask only knows those above it in this table. The parts of `sem` call one another, as the
layout of a type can need a constant, whose function has to be checked first. So `check` gives it the
functions that check and change MIR, and `sem` knows nothing else of it.

| In `sem/src`    | What it has                                      |
| --------------- | ------------------------------------------------ |
| `mods`, `paths` | modules, and what a path names                   |
| `impls`, `attr` | the `impl` of each type, attributes and roles    |
| `ty`, `lay`     | types, and where their parts are in memory       |
| `lower/`        | types of functions, patterns, and the way to MIR |
| `mir`, `graph`  | MIR, and the order of its blocks                 |
| `eval/`         | the interpreter for constants and macros         |

LLVM, Z3 and libgit2 are libraries that are loaded when something needs them. All that depends on
the system that `melo` runs on is in the cask `os`.
