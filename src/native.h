/* native.h - The functions that every program has: `__size`, `__clz`.

   Part of the Melo project, under the MIT License.
   SPDX-License-Identifier: MIT

   They do what no function can, or what a processor does in one instruction.
   Each has a number, its attributes, and how it is written in Melo; `nativeadd`
   reads these texts as any other file.  gen/native.c makes MIR of them.  */

#ifndef MELO_NATIVE_H
#define MELO_NATIVE_H

/* What stands before those that only unsafe code can call.  */
#define q_mem "#[unsafe(mem)] "

/* clang-format off */
#define natives(x)                                                             \
    /* Types and memory.  */                                                   \
    x (size, "", "__size<T>() -> usize")                                       \
    x (align, "", "__align<T>() -> usize")                                     \
    x (size_val, "", "__size_val<T>(x: &T) -> usize")                          \
    x (align_val, "", "__align_val<T>(x: &T) -> usize")                        \
    x (plain, "", "__plain<T>() -> u32")                                       \
    x (needs_drop, "", "__needs_drop<T>() -> bool")                            \
    x (type_name, "", "__type_name<T>() -> &str")                              \
    x (type_id, "", "__type_id<T>() -> u64")                                   \
    x (tag, "", "__tag<T>(x: &T) -> u32")                                      \
    x (bits, "", "__bits<U, T>(x: T) -> U")                                    \
    x (unset, q_mem, "__unset<T>() -> T")                                      \
    x (slice, q_mem, "__slice<T>(at: *const T, n: usize) -> &[T]")             \
    x (slice_mut, q_mem, "__slice_mut<T>(at: *mut T, n: usize) -> &mut [T]")   \
    x (text, q_mem, "__text(bytes: &[u8]) -> &str")                            \
    x (drop, q_mem, "__drop<T>(at: *mut T)")                                   \
    x (copy, q_mem, "__copy<T>(from: *const T, to: *mut T, n: usize)")         \
    x (fill, q_mem, "__fill(at: *mut u8, byte: u8, n: usize)")                 \
    x (compare, q_mem,                                                         \
       "__compare(a: *const u8, b: *const u8, n: usize) -> i32")               \
    x (peek, q_mem, "__peek<T>(at: *const T) -> T")                            \
    x (poke, q_mem, "__poke<T>(at: *mut T, x: T)")                             \
    /* What the program and the processor do.  */                              \
    x (assume, q_mem, "__assume(c: bool)")                                     \
    x (unreachable, q_mem, "__unreachable() -> never")                         \
    x (trap, "", "__trap() -> never")                                          \
    x (prefetch, "", "__prefetch<T>(at: *const T)")                            \
    x (pause, "", "__pause()")                                                 \
    x (cycles, "", "__cycles() -> u64")                                        \
    x (break, "", "__break()")                                                 \
    x (caller, "", "__caller() -> usize")                                      \
    x (frame, "", "__frame() -> usize")                                        \
    /* Where this is in the source.  */                                        \
    x (file, "", "__file() -> &str")                                           \
    x (line, "", "__line() -> u32")                                            \
    x (column, "", "__column() -> u32")                                        \
    /* Memory that several threads change.  HOW is the order, from 0 for       \
       relaxed to 4 for one order of all, as `Sync` in core has them.  */      \
    x (load, q_mem, "__load<T>(at: &T, how: u32) -> T")                        \
    x (store, q_mem, "__store<T>(at: &T, x: T, how: u32)")                     \
    x (swap, q_mem, "__swap<T>(at: &T, x: T, how: u32) -> T")                  \
    x (add_at, q_mem, "__add_at<T>(at: &T, x: T, how: u32) -> T")              \
    x (sub_at, q_mem, "__sub_at<T>(at: &T, x: T, how: u32) -> T")              \
    x (and_at, q_mem, "__and_at<T>(at: &T, x: T, how: u32) -> T")              \
    x (or_at, q_mem, "__or_at<T>(at: &T, x: T, how: u32) -> T")                \
    x (xor_at, q_mem, "__xor_at<T>(at: &T, x: T, how: u32) -> T")              \
    x (min_at, q_mem, "__min_at<T>(at: &T, x: T, how: u32) -> T")              \
    x (max_at, q_mem, "__max_at<T>(at: &T, x: T, how: u32) -> T")              \
    x (cas, q_mem, "__cas<T>(at: &T, old: T, new: T, how: u32) -> T")          \
    x (fence, "", "__fence(how: u32)")                                         \
    /* The bits of integers.  */                                               \
    x (clz, "", "__clz<T>(x: T) -> u32")                                       \
    x (ctz, "", "__ctz<T>(x: T) -> u32")                                       \
    x (popcnt, "", "__popcnt<T>(x: T) -> u32")                                 \
    x (bswap, "", "__bswap<T>(x: T) -> T")                                     \
    x (bitrev, "", "__bitrev<T>(x: T) -> T")                                   \
    x (rotl, "", "__rotl<T>(x: T, n: T) -> T")                                 \
    x (rotr, "", "__rotr<T>(x: T, n: T) -> T")                                 \
    x (pext, "", "__pext<T>(x: T, mask: T) -> T")                              \
    x (pdep, "", "__pdep<T>(x: T, mask: T) -> T")                              \
    x (clmul, "", "__clmul<T>(a: T, b: T) -> T")                               \
    x (mul_high, "", "__mul_high<T>(a: T, b: T) -> T")                         \
    /* Integers.  The first three say if it does not fit.  */                  \
    x (add_over, "", "__add_over<T>(a: T, b: T) -> (T, bool)")                 \
    x (sub_over, "", "__sub_over<T>(a: T, b: T) -> (T, bool)")                 \
    x (mul_over, "", "__mul_over<T>(a: T, b: T) -> (T, bool)")                 \
    x (add_sat, "", "__add_sat<T>(a: T, b: T) -> T")                           \
    x (sub_sat, "", "__sub_sat<T>(a: T, b: T) -> T")                           \
    x (mul_sat, "", "__mul_sat<T>(a: T, b: T) -> T")                           \
    x (shl_sat, "", "__shl_sat<T>(x: T, n: T) -> T")                           \
    x (min, "", "__min<T>(a: T, b: T) -> T")                                   \
    x (max, "", "__max<T>(a: T, b: T) -> T")                                   \
    /* Floats, and `abs` for integers with a sign, too.  */                    \
    x (abs, "", "__abs<T>(x: T) -> T")                                         \
    x (sign, "", "__sign<T>(x: T, sign: T) -> T")                              \
    x (sqrt, "", "__sqrt<T>(x: T) -> T")                                       \
    x (floor, "", "__floor<T>(x: T) -> T")                                     \
    x (ceil, "", "__ceil<T>(x: T) -> T")                                       \
    x (trunc, "", "__trunc<T>(x: T) -> T")                                     \
    x (round, "", "__round<T>(x: T) -> T")                                     \
    x (even, "", "__even<T>(x: T) -> T")                                       \
    /* Which way an `if` goes nearly always.  */                               \
    x (likely, "", "__likely(c: bool) -> bool")                                \
    x (unlikely, "", "__unlikely(c: bool) -> bool")                            \
    /* Arrays of up to 128 numbers, which LLVM computes with at once.  Many    \
       of the functions above take them, too.  The first 16 are in the order   \
       of the operators.  */                                                   \
    x (add, "", "__add<T>(a: T, b: T) -> T")                                   \
    x (sub, "", "__sub<T>(a: T, b: T) -> T")                                   \
    x (mul, "", "__mul<T>(a: T, b: T) -> T")                                   \
    x (div, "", "__div<T>(a: T, b: T) -> T")                                   \
    x (rem, "", "__rem<T>(a: T, b: T) -> T")                                   \
    x (and, "", "__and<T>(a: T, b: T) -> T")                                   \
    x (or, "", "__or<T>(a: T, b: T) -> T")                                     \
    x (xor, "", "__xor<T>(a: T, b: T) -> T")                                   \
    x (shl, "", "__shl<T>(a: T, n: u32) -> T")                                 \
    x (shr, "", "__shr<T>(a: T, n: u32) -> T")                                 \
    x (eq, "", "__eq<M, T>(a: T, b: T) -> M")                                  \
    x (ne, "", "__ne<M, T>(a: T, b: T) -> M")                                  \
    x (lt, "", "__lt<M, T>(a: T, b: T) -> M")                                  \
    x (le, "", "__le<M, T>(a: T, b: T) -> M")                                  \
    x (gt, "", "__gt<M, T>(a: T, b: T) -> M")                                  \
    x (ge, "", "__ge<M, T>(a: T, b: T) -> M")                                  \
    x (add_wrap, "", "__add_wrap<T>(a: T, b: T) -> T")                         \
    x (sub_wrap, "", "__sub_wrap<T>(a: T, b: T) -> T")                         \
    x (mul_wrap, "", "__mul_wrap<T>(a: T, b: T) -> T")                         \
    x (neg, "", "__neg<T>(x: T) -> T")                                         \
    x (not, "", "__not<T>(x: T) -> T")                                         \
    x (cast, "", "__cast<U, T>(x: T) -> U")                                    \
    x (pick, "", "__pick<M, T>(m: M, a: T, b: T) -> T")                        \
    x (shuffle, "", "__shuffle<U, T, I>(x: T, at: I) -> U")                    \
    /* One number of all.  Floats are added in pairs.  */                      \
    x (sum, "", "__sum<U, T>(x: T) -> U")                                      \
    x (product, "", "__product<U, T>(x: T) -> U")                              \
    x (least, "", "__least<U, T>(x: T) -> U")                                  \
    x (most, "", "__most<U, T>(x: T) -> U")                                    \
    x (mask, "", "__mask<U, T>(x: T) -> U")                                    \
    /* How many T a register of the processor holds.  */                       \
    x (lanes, "", "__lanes<T>() -> usize")
/* clang-format on */

/* Their numbers.  Those from `clz` on are computations of a number.  */
enum native
{
    q_none,
#define onenative(name, attrs, text) q_##name,
    natives (onenative)
#undef onenative
};

#endif /* MELO_NATIVE_H */
