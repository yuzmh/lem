/* ids.h - Numbers that the compiler and its back end share.

   Part of the Melo project, under the MIT License.
   SPDX-License-Identifier: MIT

   Made by `melo test -k llvm` from cask/base/src/ids.me.  Change that one.  */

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

#define nativeids(x) \
    x (q_none, 0) \
    x (q_size, 1) \
    x (q_align, 2) \
    x (q_size_val, 3) \
    x (q_align_val, 4) \
    x (q_plain, 5) \
    x (q_needs_drop, 6) \
    x (q_type_name, 7) \
    x (q_type_id, 8) \
    x (q_tag, 9) \
    x (q_bits, 10) \
    x (q_unset, 11) \
    x (q_slice, 12) \
    x (q_slice_mut, 13) \
    x (q_text, 14) \
    x (q_drop, 15) \
    x (q_copy, 16) \
    x (q_fill, 17) \
    x (q_compare, 18) \
    x (q_peek, 19) \
    x (q_poke, 20) \
    x (q_assume, 21) \
    x (q_unreachable, 22) \
    x (q_trap, 23) \
    x (q_panic, 24) \
    x (q_prefetch, 25) \
    x (q_pause, 26) \
    x (q_cycles, 27) \
    x (q_break, 28) \
    x (q_caller, 29) \
    x (q_frame, 30) \
    x (q_file, 31) \
    x (q_line, 32) \
    x (q_column, 33) \
    x (q_load, 34) \
    x (q_store, 35) \
    x (q_swap, 36) \
    x (q_add_at, 37) \
    x (q_sub_at, 38) \
    x (q_and_at, 39) \
    x (q_or_at, 40) \
    x (q_xor_at, 41) \
    x (q_min_at, 42) \
    x (q_max_at, 43) \
    x (q_cas, 44) \
    x (q_fence, 45) \
    x (q_clz, 46) \
    x (q_ctz, 47) \
    x (q_popcnt, 48) \
    x (q_bswap, 49) \
    x (q_bitrev, 50) \
    x (q_rotl, 51) \
    x (q_rotr, 52) \
    x (q_pext, 53) \
    x (q_pdep, 54) \
    x (q_clmul, 55) \
    x (q_mul_high, 56) \
    x (q_add_over, 57) \
    x (q_sub_over, 58) \
    x (q_mul_over, 59) \
    x (q_add_sat, 60) \
    x (q_sub_sat, 61) \
    x (q_mul_sat, 62) \
    x (q_shl_sat, 63) \
    x (q_min, 64) \
    x (q_max, 65) \
    x (q_abs, 66) \
    x (q_sign, 67) \
    x (q_sqrt, 68) \
    x (q_floor, 69) \
    x (q_ceil, 70) \
    x (q_trunc, 71) \
    x (q_round, 72) \
    x (q_even, 73) \
    x (q_likely, 74) \
    x (q_unlikely, 75) \
    x (q_add, 76) \
    x (q_sub, 77) \
    x (q_mul, 78) \
    x (q_div, 79) \
    x (q_rem, 80) \
    x (q_and, 81) \
    x (q_or, 82) \
    x (q_xor, 83) \
    x (q_shl, 84) \
    x (q_shr, 85) \
    x (q_eq, 86) \
    x (q_ne, 87) \
    x (q_lt, 88) \
    x (q_le, 89) \
    x (q_gt, 90) \
    x (q_ge, 91) \
    x (q_add_wrap, 92) \
    x (q_sub_wrap, 93) \
    x (q_mul_wrap, 94) \
    x (q_neg, 95) \
    x (q_not, 96) \
    x (q_cast, 97) \
    x (q_pick, 98) \
    x (q_shuffle, 99) \
    x (q_sum, 100) \
    x (q_product, 101) \
    x (q_least, 102) \
    x (q_most, 103) \
    x (q_mask, 104) \
    x (q_lanes, 105)

#define levelids(x) \
    x (l_raw, 0) \
    x (l_dev, 1) \
    x (l_min, 2) \
    x (l_max, 3)

#define ltoids(x) \
    x (lto_off, 0) \
    x (lto_thin, 1) \
    x (lto_full, 2)

#define outputids(x) \
    x (out_exe, 0) \
    x (out_dyn, 1) \
    x (out_lib, 2) \
    x (out_obj, 3) \
    x (out_asm, 4) \
    x (out_llvm, 5) \
    x (out_c, 6) \
    x (out_mir, 7) \
    x (out_nothing, 8)

#define wordids(x) \
    x (name_cold, 63) \
    x (name_expose, 70) \
    x (name_name, 45) \
    x (name_section, 89) \
    x (name_target, 90) \
    x (name_thread, 92) \
    x (name_weak, 96) \
    x (name_any, 131) \
    x (name_memory, 148)

#define roleids(x) \
    x (r_panic, 45) \
    x (r_args, 49)
/* clang-format on */

#endif /* MELO_IDS_H */
