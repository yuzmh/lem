# Functions of the compiler

Their names begin with `__`. They need no `use` and no `core`, and nobody can declare such a name
again. They do what no other function could, or what a processor does in one instruction. In a
`const`, they give the same result as when the program runs. What a processor lacks is computed with
other instructions, without a library.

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

"`mem`" in a table means that the call needs `#[unsafe(mem)]`.

## Types and memory

| Function                             | Result or effect                                                 |
| ------------------------------------ | ---------------------------------------------------------------- |
| `__size<T>()`, `__align<T>()`        | the bytes of a `T`, and what its address is a multiple of        |
| `__size_val(&x)`, `__align_val(&x)`  | the same for a value, which can be an object or a slice          |
| `__plain<T>()`                       | 1 if equal bytes mean equal values, 2 if they order them, else 0 |
| `__needs_drop<T>()`                  | whether something happens when a `T` ends                        |
| `__type_name<T>()`, `__type_id<T>()` | the name of a type, and a number that no other one has           |
| `__tag(&x)`                          | the number of the variant of an enum                             |
| `__bits<U>(x)`                       | the bytes of `x` as a `U` of the same size                       |
| `__unset<T>()`                       | an array of integers that nobody has set; `mem`                  |
| `__slice(p, n)`, `__slice_mut(p, n)` | a slice of `n` elements from a pointer; `mem`                    |
| `__text(bytes)`                      | a `&str` of bytes that are UTF-8; `mem`                          |
| `__drop(p)`                          | ends the value there; `mem`                                      |
| `__copy(from, to, n)`                | moves `n` values; the areas may overlap; `mem`                   |
| `__fill(to, byte, n)`                | sets `n` bytes; `mem`                                            |
| `__compare(a, b, n)`                 | the order of `n` bytes, as an `i32`; `mem`                       |
| `__peek(p)`, `__poke(p, x)`          | reads or writes a device; none left out or moved; `mem`          |

## The program and the processor

| Function                       | Result or effect                                   |
| ------------------------------ | -------------------------------------------------- |
| `__assume(c)`                  | promises that `c` holds; `mem`                     |
| `__unreachable()`              | promises that this is never reached; `mem`         |
| `__trap()`                     | ends the program with an instruction that is none  |
| `__prefetch(p)`                | loads memory into the cache                        |
| `__pause()`                    | waits a moment in a loop that spins                |
| `__cycles()`                   | the counter of the processor, as a `u64`           |
| `__break()`                    | stops in a debugger                                |
| `__caller()`, `__frame()`      | the address this returns to, and that of its frame |
| `__file() __line() __column()` | where this is in the source                        |
| `__likely(c)`, `__unlikely(c)` | `c`, and which way it nearly always goes           |

## Atomics

`how` is the order: 0 `Relaxed`, 1 `Acquire`, 2 `Release`, 3 `AcqRel`, 4 `SeqCst`. All need `mem`
except `__fence`. [`Atomic`](../tour/atomics.md) makes them safe.

| Function                                  | Result or effect                            |
| ----------------------------------------- | ------------------------------------------- |
| `__load(&x, how)`                         | the value                                   |
| `__store(&x, v, how)`                     | sets it                                     |
| `__swap(&x, v, how)`                      | sets it, returns the value from before      |
| `__add_at`, also `sub and or xor min max` | the same with what it computes from both    |
| `__cas(&x, old, new, how)`                | sets it if it is `old`, returns what it was |
| `__fence(how)`                            | orders all memory around it                 |

## Integers

| Function                                  | Result                                             |
| ----------------------------------------- | -------------------------------------------------- |
| `__clz(x) __ctz(x) __popcnt(x)`           | zeros at the front, at the end, and ones; a `u32`  |
| `__bswap(x) __bitrev(x)`                  | the bytes, or the bits, the other way round        |
| `__rotl(x, n)`, `__rotr(x, n)`            | the bits turned around                             |
| `__pext(x, m)`, `__pdep(x, m)`            | the bits of `x` under `m` gathered; and spread out |
| `__clmul(a, b)`                           | a product without carries, for checksums           |
| `__mul_high(a, b)`                        | the upper half of a product                        |
| `__add_over __sub_over __mul_over`        | the wrapped result, and whether it does not fit    |
| `__add_sat __sub_sat __mul_sat __shl_sat` | the closest number that fits                       |
| `__min(a, b)`, `__max(a, b)`              | the smaller and the larger one                     |

## Arrays of numbers

These take arrays of up to 128 numbers, and do the same with each of them. They are what
[`Simd`](../cask/simd.md) is made of. `min max abs sign sqrt floor ceil trunc round even add_sat
sub_sat bswap bitrev rotl rotr` from the other tables take such arrays, too.

| Function                              | Result                                                      |
| ------------------------------------- | ----------------------------------------------------------- |
| `__add __sub __mul __div __rem __neg` | of each number; the program ends if an integer does not fit |
| `__add_wrap __sub_wrap __mul_wrap`    | the same, wrapping around                                   |
| `__and __or __xor __not`              | bits of integers, logic on `bool`                           |
| `__shl(a, n)`, `__shr(a, n)`          | all shifted by `n` bits                                     |
| `__eq __ne __lt __le __gt __ge`       | an array of `bool`                                          |
| `__pick(m, a, b)`                     | from `a` where `m` is true, else from `b`                   |
| `__cast<U>(a)`                        | each number as in the array `U`                             |
| `__shuffle<U>(a, at)`                 | the array `U` of the numbers at the places `at`             |
| `__sum<T>(a)`, `__product<T>(a)`      | one number; floats are added in pairs                       |
| `__least<T>(a)`, `__most<T>(a)`       | the smallest and the largest; of `bool`, all and any        |
| `__mask<U>(a)`                        | an integer with a bit for each `bool`                       |
| `__lanes<T>()`                        | how many `T` a register of the processor holds              |

## Floats

| Function                   | Result                                                         |
| -------------------------- | -------------------------------------------------------------- |
| `__abs(x)`, `__sign(x, s)` | without the sign, also for integers with one; with that of `s` |
| `__sqrt(x)`                | the square root, where [`when(root)`](when.md) holds           |
| `__floor __ceil __trunc`   | the integer below, above, and toward zero                      |
| `__round __even`           | the closest integer, halves away from zero, or to even         |
