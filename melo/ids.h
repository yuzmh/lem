/* ids.h - Numbers that the compiler and its back end share.

   Part of the Melo project, under the MIT License.
   SPDX-License-Identifier: MIT

   Made by `melo run` in this folder from src/ids.me.  Change that one.  */

#ifndef MELO_IDS_H
#define MELO_IDS_H

/* clang-format off */

#define opids(x) \
    x (o_add, 0) \
    x (o_sub, 1) \
    x (o_mul, 2) \
    x (o_div, 3) \
    x (o_rem, 4) \
    x (o_and, 5) \
    x (o_or, 6) \
    x (o_xor, 7) \
    x (o_shl, 8) \
    x (o_shr, 9) \
    x (o_eq, 10) \
    x (o_ne, 11) \
    x (o_lt, 12) \
    x (o_le, 13) \
    x (o_gt, 14) \
    x (o_ge, 15) \
    x (o_addw, 16) \
    x (o_subw, 17) \
    x (o_mulw, 18) \
    x (o_cmp, 19) \
    x (o_both, 20) \
    x (o_either, 21) \
    x (o_not, 22) \
    x (o_neg, 23)

#define typeids(x) \
    x (t_none, 0) \
    x (t_never, 1) \
    x (t_bool, 2) \
    x (t_int, 3) \
    x (t_float, 4) \
    x (t_tree, 5) \
    x (t_ref, 6) \
    x (t_ptr, 7) \
    x (t_fn, 8) \
    x (t_array, 9) \
    x (t_slice, 10) \
    x (t_str, 11) \
    x (t_dyn, 12) \
    x (t_tuple, 13) \
    x (t_gen, 14) \
    x (t_closure, 15) \
    x (t_struct, 16) \
    x (t_enum, 17) \
    x (t_refine, 18) \
    x (t_value, 19) \
    x (t_later, 20)

#define operandids(x) \
    x (v_none, 0) \
    x (v_copy, 1) \
    x (v_move, 2) \
    x (v_const, 3)

#define stepids(x) \
    x (p_deref, 0) \
    x (p_field, 1) \
    x (p_index, 2) \
    x (p_variant, 3)

#define stmtids(x) \
    x (s_none, 0) \
    x (s_use, 1) \
    x (s_bin, 2) \
    x (s_un, 3) \
    x (s_cast, 4) \
    x (s_ref, 5) \
    x (s_addr, 6) \
    x (s_len, 7) \
    x (s_make, 8) \
    x (s_fill, 9) \
    x (s_tag, 10) \
    x (s_call, 11) \
    x (s_offset, 12) \
    x (s_check, 13) \
    x (s_bound, 14) \
    x (s_assume, 15) \
    x (s_drop, 16) \
    x (s_dead, 17) \
    x (s_tree, 18) \
    x (s_quote, 19) \
    x (s_atomic, 20) \
    x (s_asm, 21) \
    x (s_compare, 22) \
    x (s_copy, 23) \
    x (s_math, 24) \
    x (s_does, 25) \
    x (s_lanes, 26) \
    x (s_phi, 27)

#define endids(x) \
    x (e_none, 0) \
    x (e_goto, 1) \
    x (e_if, 2) \
    x (e_return, 3) \
    x (e_yield, 4) \
    x (e_stop, 5)
/* clang-format on */

#endif /* MELO_IDS_H */
