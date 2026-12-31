# Reference

All that the language has, in short. The [guide](index.md) explains it with examples.

## Words

`as break const continue dyn else enum extern false fn for if impl in let loop macro match mod mut pub return static struct trait true type use where while yield`

`self`, `Self`, `quote`, `each` and the native types have a meaning only at certain places. All
other names are free: a letter or `_`, and then letters, digits and `_`.

## Literals

| Written as                             | Meaning                    |
| -------------------------------------- | -------------------------- |
| `42`, `1_000`, `0xff`, `0o17`, `0b101` | an integer                 |
| `42u8`                                 | an integer with a type     |
| `1.5`, `2e10`, `1.5f32`, `1f32`        | a float                    |
| `'a'`, `'\n'`, `'\u{e9}'`              | the number of a character  |
| `"text"`                               | a `&str`                   |
| `true`, `false`                        | a `bool`                   |
| `[1, 2, 3]`, `[0; 8]`                  | an array                   |
| `(1, true)`, `()`                      | a tuple, and the empty one |

Escapes: `\n \t \r \0 \\ \" \'`, `\x41`, `\u{e9}`. Comments: `// ...` and `/* ... */`.

## Types

| Type                               | Meaning                                                        | Size in bytes   |
| ---------------------------------- | -------------------------------------------------------------- | --------------- |
| `u8` to `u128`, `i8` to `i128`     | integers                                                       | 1 to 16         |
| `usize`, `isize`                   | integers as wide as an address                                 | 4 or 8          |
| `f16`, `f32`, `f64`, `f80`, `f128` | floats                                                         | 2, 4, 8, 16, 16 |
| `bool`                             | `true` or `false`                                              | 1               |
| `()`, `never`                      | nothing, and what does not return                              | 0               |
| `[T; N]`, `(T, U)`                 | an array, a tuple                                              | of the parts    |
| `&T`, `&mut T`                     | a reference                                                    | of a `usize`    |
| `&[T]`, `&mut [T]`, `&str`         | a reference with a length                                      | of two `usize`  |
| `&dyn Trait`, `&mut dyn Trait`     | a reference with a table                                       | of two `usize`  |
| `&dyn fn(T) -> U`                  | the same for what can be called                                | of two `usize`  |
| `impl Trait`, `impl fn(T) -> U`    | a result whose type has no name, such as a [generator](gen.md) | of this type    |
| `*const T`, `*mut T`               | a pointer                                                      | of a `usize`    |
| `fn(T, U) -> V`                    | a function                                                     | of a `usize`    |

More in [Values and types](value.md).

## Items

| Written as                                      | Meaning                                              |
| ----------------------------------------------- | ---------------------------------------------------- |
| `fn f(a: T, mut b: U) -> V { }`                 | a function                                           |
| `const fn f() { }`                              | one that can run in the compiler                     |
| `fn f<T: A + B, N: usize, F: fn(T) -> U>() { }` | with parameters in `<>`                              |
| `struct S { a: T, pub b: U }`                   | a struct                                             |
| `struct S(T, U);`, `struct S;`                  | without names, and without fields                    |
| `enum E { A, B = 5, C(T), D { x: T } }`         | an enum                                              |
| `impl S { }`, `impl Trait for S { }`            | functions of a type                                  |
| `trait T { fn f(&self); fn g() { } }`           | a trait                                              |
| `trait T<U>: A { type V; const N: u32; }`       | with a parameter, a type and a constant; needs `A`   |
| `fn f<T>() where T: A, S<T>: B { }`             | with bounds behind `where`, also for an `impl`       |
| `type T<N: usize> = U where self < N;`          | another name for a type, with a condition or without |
| `const N: T = x;`, `static N: T = x;`           | [constants](const.md)                                |
| `macro m(x: Expr) -> Expr { }`                  | a [macro](macro.md)                                  |
| `mod m { }`                                     | a module                                             |
| `use a::b;`, `use a::{b, c as d};`              | names of other modules                               |
| `extern "C" { fn f(x: i32); }`                  | functions of C                                       |
| `pub` before an item                            | visible outside of its module                        |
| `m!(...);`                                      | the items that a macro makes                         |

## Statements and expressions

| Written as                                          | Meaning                                                          |
| --------------------------------------------------- | ---------------------------------------------------------------- |
| `let p = x;`, `let p: T = x;`, `let a;`             | variables; `p` is a [pattern](match.md)                          |
| `x = y;`, `x += y;`                                 | assigns. Also `-= *= /= %= &= \|= ^= <<= >>=` and `+%= -%= *%=`. |
| `{ ...; x }`                                        | a block, with the value `x`                                      |
| `if c { } else if d { } else { }`                   | `c` can be `let p = x`                                           |
| `match x { p => y, q if c => { } }`                 | the first arm that fits                                          |
| `while c { }`, `loop { }`, `for p in x { }`         | loops                                                            |
| `break;`, `break x;`, `continue;`                   | the end of a loop, or of a turn                                  |
| `return;`, `return x;`                              | the end of a function                                            |
| `yield x;`, `yield each g;`                         | in a generator                                                   |
| `f(x)`, `a.f(x)`, `S::f(x)`, `f::<T>(x)`            | calls                                                            |
| `a.x`, `a.0`, `a[i]`, `a[i..j]`, `a[i..]`, `a[..j]` | parts                                                            |
| `S { a: x, b }`, `S(x)`, `E::C(x)`                  | makes a value                                                    |
| `\|x\| y`, `\|x: T\| -> U { }`                      | a [closure](fn.md#closures)                                      |
| `m!(x)`                                             | a macro                                                          |
| `x?`                                                | the value, or [leaves](fn.md#errors)                             |
| `x as T`                                            | [converts](value.md#conversions)                                 |
| `&x`, `&mut x`, `*x`                                | borrows, and what is behind it                                   |

## Operators

Those at the top bind the strongest. Operators of one row go from left to right.

| Operators             | Meaning                                      |
| --------------------- | -------------------------------------------- |
| `f(x) a.b a[i] x?`    | behind a value                               |
| `- ! * & &mut`        | before a value                               |
| `as`                  | conversion                                   |
| `* / % *%`            | products                                     |
| `+ - +% -%`           | sums                                         |
| `<< >>`               | shifts                                       |
| `&`                   | and, for bits                                |
| `^`                   | exclusive or                                 |
| `\|`                  | or                                           |
| `== != < <= > >= <=>` | comparisons, which do not follow one another |
| `&&`                  | and, for `bool`                              |
| `\|\|`                | or, for `bool`                               |
| `.. ..=`              | ranges                                       |
| `= += -=` ...         | assignments                                  |

## Functions of the compiler

Their names begin with `__`. They need no `use` and no `core`, and nobody can declare one of these
names again. They do what no other function could, or what a processor does in one instruction. In a
`const` they give the same result as at run time.

```rust
#[test]
fn natives() {
    assert!(__clz(1u32) == 31 && __ctz(8u64) == 3 && __popcnt(255u8) == 8);
    assert!(__bswap(0x1234u16) == 0x3412);

    let (sum, over) = __add_over(250u8, 10);

    assert!(sum == 4 && over && __add_sat(250u8, 10) == 255);
    assert!(__floor(-1.5f64) == -2.0 && __even(2.5f32) == 2.0);
}
```

| Types and memory                         | Meaning                                                           |
| ---------------------------------------- | ----------------------------------------------------------------- |
| `__size::<T>()`, `__align::<T>()`        | the bytes of a `T`, and what its address is a multiple of         |
| `__size_val(&x)`, `__align_val(&x)`      | the same for a value, which can be an object or a slice           |
| `__bits::<U>(x)`                         | the bytes of a number as another one of the same size             |
| `__tag(&x)`                              | the number of the variant that an enum has                        |
| `__type_name::<T>()`, `__type_id::<T>()` | the name of a type, and a number that no other one has            |
| `__needs_drop::<T>()`                    | whether something happens when a `T` ends                         |
| `__plain::<T>()`                         | 1 if equal bytes mean equal values, 2 if they order them, or 0    |
| `__slice(p, n)`, `__slice_mut(p, n)`     | a slice of `n` elements from a pointer. Needs `mem`.              |
| `__text(bytes)`                          | a `&str` of bytes that are UTF-8. Needs `mem`.                    |
| `__copy(from, to, n)`                    | moves `n` values, and the areas can overlap. Needs `mem`.         |
| `__fill(to, byte, n)`                    | sets `n` bytes. Needs `mem`.                                      |
| `__compare(a, b, n)`                     | the order of `n` bytes, as an `i32`. Needs `mem`.                 |
| `__peek(p)`, `__poke(p, x)`              | reads or writes a device: none is left out or moved. Needs `mem`. |
| `__drop(p)`                              | ends the value there. Needs `mem`.                                |
| `__unset::<[u8; N]>()`                   | an array of integers that nobody has set. Needs `mem`.            |

| Integers                           | Meaning                                                      |
| ---------------------------------- | ------------------------------------------------------------ |
| `__clz __ctz __popcnt`             | zeros at the front, zeros at the end, and ones, as a `u32`   |
| `__bswap __bitrev`                 | the bytes, or the bits, the other way round                  |
| `__rotl(x, n)`, `__rotr(x, n)`     | the bits turned around                                       |
| `__add_over __sub_over __mul_over` | the wrapped result, and whether the true one does not fit    |
| `__add_sat __sub_sat`              | the closest number that fits                                 |
| `__mul_sat __shl_sat`              | the same for a product, and for `<<`                         |
| `__mul_high(a, b)`                 | the upper half of a product                                  |
| `__pext(x, m)`, `__pdep(x, m)`     | the bits of `x` under those of `m`, together; and back again |
| `__clmul(a, b)`                    | a product without carries, for checksums                     |
| `__min __max`                      | the smaller and the larger one                               |

| Floats                     | Meaning                                                     |
| -------------------------- | ----------------------------------------------------------- |
| `__floor __ceil __trunc`   | the integer below, above, and towards zero                  |
| `__round __even`           | the closest integer, with halves away from zero, or to even |
| `__abs(x)`, `__sign(x, s)` | without its sign, also for integers, and with that of `s`   |
| `__sqrt`                   | the square root, where [`when(root)`](attr.md) holds        |

| The program and the processor    | Meaning                                                    |
| -------------------------------- | ---------------------------------------------------------- |
| `__likely(c)`, `__unlikely(c)`   | `c`, and which way it nearly always goes                   |
| `__assume(c)`, `__unreachable()` | promises that this holds, or is never reached. Need `mem`. |
| `__trap()`                       | ends the program with an instruction that is none          |
| `__prefetch(p)`                  | loads memory into the cache                                |
| `__pause()`                      | waits for a moment in a loop that spins                    |
| `__break()`                      | stops in a debugger                                        |
| `__caller()`, `__frame()`        | the address this returns to, and that of its frame         |
| `__file() __line() __column()`   | where this is in the source                                |
| `__cycles()`                     | the counter of the processor, as a `u64`                   |

| Memory that threads share                 | Meaning                                         |
| ----------------------------------------- | ----------------------------------------------- |
| `__load(&x, how)`                         | the value                                       |
| `__store(&x, v, how)`                     | sets it                                         |
| `__swap(&x, v, how)`                      | sets it, and returns the value from before      |
| `__add_at`, also `sub and or xor min max` | the same with what it computes from both        |
| `__cas(&x, old, new, how)`                | sets it if it is `old`, and returns what it was |
| `__fence(how)`                            | orders all memory around it                     |

These need `mem`, all but `__fence`. [`Atomic`](atomic.md) makes them safe, and says what `how` is.

What a processor lacks is computed from other instructions, without a library.

## What native types can do

| Written                       | Meaning                                                               |
| ----------------------------- | --------------------------------------------------------------------- |
| `swap(a, b)`, `replace(a, x)` | exchanges two places, or puts `x` into one and returns what was there |
| `core::mem::take(a)`          | the same with the default value                                       |
| `core::mem::keep(x)`          | `x`, about which the optimizer knows nothing                          |
| `a.len()`                     | the length of an array, a slice or a text                             |
| `p.at(i)`                     | the pointer `i` elements further                                      |
| `p.read()`, `p.write(x)`      | moves out of memory, or into it. Needs `mem`.                         |
| `g.next()`                    | the next value of a generator, an `Option`                            |
| `assert!(c)`                  | ends the program if `c` is false                                      |
| `panic!()`, `panic!("why")`   | ends the program                                                      |
| `asm!("...", ...)`            | [instructions](asm.md). Needs `asm`.                                  |

## In macros

| Name                                                   | Meaning                                            |
| ------------------------------------------------------ | -------------------------------------------------- |
| `Expr Type Item Items [Expr]`                          | the types of [trees](macro.md#the-kinds-of-macros) |
| `quote { }`, `$x`, `${ x }`                            | a tree, and others in it                           |
| `a + b`                                                | joins `Items`                                      |
| `item.name() item.isenum() item.count() item.field(i)` | what an item has                                   |
| `f.name() f.type() f.count() f.field(i)`               | what a field or a variant has                      |
| `text(s) number(n) ident(s)`                           | trees from values                                  |
| `error(s)`                                             | an error at the call                               |

## Attributes

[Attributes](attr.md) explains each of them.

| For            | Names                                                                           |
| -------------- | ------------------------------------------------------------------------------- |
| conditions     | `pre post inv`                                                                  |
| promises       | `pure no_alloc no_panic must_use`                                               |
| safety         | `unsafe`                                                                        |
| features       | `enable disable forbid`                                                         |
| choice         | `when test bench`                                                               |
| types          | `derive try bare repr packed align open dyn`                                    |
| speed          | `inline hot cold likely unlikely vectorize unroll target`                       |
| linking        | `expose name section weak`                                                      |
| messages       | `deprecated allow deny`                                                         |
| standard casks | [`op drop copy range tuple panic alloc global`](core.md#a-core-of-your-own) |

Features: `f16 f80 f128 float macro generic mem ffi asm`, and `unsafe` for
`mem ffi asm`.

Names in `when`:
`os arch abi target word little big unix libc root cpu profile debug test bench has(...)`, and those
of `-d NAME=VALUE`.

The pages on [`core`](core.md), [`std`](std.md) and [`alloc`](alloc.md) list what the standard casks
have.
