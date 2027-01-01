/* word.h - The names that mean something to the compiler.

   Part of the Melo project, under the MIT License.
   SPDX-License-Identifier: MIT

   They are the first ones, so each has a number that C knows, and to compare
   two names compares two numbers.  */

#ifndef MELO_WORD_H
#define MELO_WORD_H

/* clang-format off */
#define words(x)                                                               \
    /* What native types can do, and trees in macros.  */                      \
    x (len) x (bytes) x (at) x (read) x (write) x (next)                       \
    x (add) x (sub) x (and) x (or) x (xor) x (min) x (max) x (name)            \
    x (isenum) x (count) x (field) x (type) x (text) x (has) x (istext)        \
    /* The kinds of trees.  */                                                 \
    x (Expr) x (Type) x (Item) x (Items)                                       \
    /* The attributes.  */                                                     \
    x (align) x (alloc) x (atomic) x (allow) x (args) x (bare) x (bench)       \
    x (cold) x (copy) x (default) x (deprecated) x (derive) x (drop) x (dyn) x (enable)    \
    x (expose) x (forbid) x (global) x (inline) x (late)                       \
    x (inv) x (likely) x (must_use) x (no_alloc) x (no_panic) x (op)           \
    x (open) x (packed) x (panic) x (post) x (pre) x (pure) x (rem) x (repr)   \
    x (section) x (target) x (test) x (try) x (tuple) x (unlikely)             \
    x (unroll) x (unsafe) x (vectorize) x (weak)                               \
    /* The operators that a trait can be for.  */                              \
    x (mul) x (div) x (shl) x (shr) x (eq) x (cmp) x (not) x (neg) x (deref)   \
    x (deref_mut) x (add_assign) x (sub_assign) x (mul_assign)                 \
    x (div_assign) x (rem_assign) x (and_assign) x (or_assign)                 \
    x (xor_assign) x (shl_assign) x (shr_assign) x (index) x (index_mut)       \
    x (add_wrap) x (sub_wrap) x (mul_wrap) x (from)                            \
    /* The features.  */                                                       \
    x (f16) x (f80) x (f128) x (macro) x (float) x (generic) x (mem) x (ffi)   \
    x (asm)                                                                    \
    /* Others.  */                                                             \
    x (_) x (always) x (any) x (assert) x (C) x (c) x (clobber) x (each)       \
    x (end) x (error) x (given) x (ident) x (in) x (inout) x (int) x (list)    \
    x (main) x (memory) x (never) x (new) x (number) x (out) x (quote)         \
    x (result) x (scalar) x (gen) x (send) x (Self) x (self) x (start)         \
    x (unused) x (usize) x (value) x (when) x (range)                          \
    /* The keys of cask.melo, and what `when` can ask for.  */                 \
    x (cask) x (casks) x (work) x (build) x (feat) x (dep) x (profile)         \
    x (version) x (link) x (debug) x (lto) x (root) x (run) x (script) x (std) \
    x (core) x (none) x (os) x (arch) x (abi) x (word) x (cpu) x (unix)        \
    x (apple) x (libc) x (big) x (little) x (simd)
/* clang-format on */

enum word
{
    name_unset,
#define oneword(name) name_##name,
    words (oneword)
#undef oneword
};

#endif /* MELO_WORD_H */
