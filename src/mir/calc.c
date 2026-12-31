/* calc.c - Computes with numbers in the compiler.

   Part of the LEM project, under the MIT License.
   SPDX-License-Identifier: MIT.  */

#include "mir/run.h"
#include <math.h>

void
stopped (const mir_t *m, const stmt_t *s)
{
    bool isown = s->kind == s_check && s->b;

    fail (s->pos, "%s%s", reasonof (m, s),
          isown ? "" : " while the program is compiled");
}

bool
fold (const stmt_t *s, type_t t, uwide_t a, uwide_t b, uwide_t *to)
{
    a = wrap (t, a);
    b = wrap (t, b);

    bool issigned = T (t)->issigned, isover = false;
    wide_t x = a, y = b;
    uwide_t v = 0;
    int order = issigned ? (x > y) - (x < y) : (a > b) - (a < b);
    op_t op = (op_t)s->op;

    switch (op)
    {
    case o_add:
    case o_addw:
        isover = issigned ? __builtin_add_overflow (x, y, &x)
                          : __builtin_add_overflow (a, b, &v);
        v = a + b;
        break;
    case o_sub:
    case o_subw:
        isover = issigned ? __builtin_sub_overflow (x, y, &x)
                          : __builtin_sub_overflow (a, b, &v);
        v = a - b;
        break;
    case o_mul:
    case o_mulw:
        isover = issigned ? __builtin_mul_overflow (x, y, &x)
                          : __builtin_mul_overflow (a, b, &v);
        v = a * b;
        break;
    case o_div:
    case o_rem:
        if (!b)
            return false;

        if (issigned && y == -1)
        {
            isover = x == typemin (t);
            v = op == o_div ? -a : 0;
        }
        else
            v = issigned      ? (uwide_t)(op == o_div ? x / y : x % y)
                : op == o_div ? a / b
                              : a % b;
        break;
    case o_and:
        v = a & b;
        break;
    case o_or:
        v = a | b;
        break;
    case o_xor:
        v = a ^ b;
        break;
    case o_shl:
    case o_shr:
        if (b >= T (t)->bits)
            return false;

        v = op == o_shl ? a << (unsigned)b
            : issigned  ? (uwide_t)(x >> (unsigned)b)
                        : a >> (unsigned)b;
        break;
    case o_cmp:
        *to = order + 1;

        return true;
    default:
        v = op == o_eq   ? order == 0
            : op == o_ne ? order != 0
            : op == o_lt ? order < 0
            : op == o_le ? order <= 0
            : op == o_gt ? order > 0
                         : order >= 0;
        *to = v;

        return true;
    }

    *to = wrap (t, v);

    return !s->check || (!isover && *to == v);
}

uwide_t
foldmath (enum native q, type_t t, uwide_t a, uwide_t b)
{
    uint32_t bits = T (t)->bits, by = (uint32_t)(b % bits);
    uwide_t all = ~(uwide_t)0 >> (128 - bits), x = a & all, v = 0;
    bool issigned = T (t)->issigned, isover;
    uint32_t to = 0;
    wide_t p = wrap (t, a), q_ = wrap (t, b);

    switch (q)
    {
    case q_clz:
        while (bits && !(x >> (bits - 1)))
            bits--;

        return T (t)->bits - bits;

    case q_ctz:
        while (v < bits && !(x >> v & 1))
            v++;

        return v;

    case q_popcnt:
        for (; x; x &= x - 1)
            v++;

        return v;

    case q_bswap:
        for (uint32_t i = 0; i < bits; i += 8)
            v = v << 8 | (x >> i & 255);

        return wrap (t, v);

    case q_bitrev:
        for (uint32_t i = 0; i < bits; i++)
            v = v << 1 | (x >> i & 1);

        return wrap (t, v);

    case q_rotr:
        by = (bits - by) % bits;
        /* Fall through.  */

    case q_rotl:
        return wrap (t, by ? x << by | x >> (bits - by) : x);

    case q_pext:
        for (uint32_t i = 0; i < bits; i++)
            if (b >> i & 1)
                v |= (x >> i & 1) << to++;

        return wrap (t, v);

    case q_pdep:
        for (uint32_t i = 0; i < bits; i++)
            if (b >> i & 1)
                v |= (x >> to++ & 1) << i;

        return wrap (t, v);

    case q_clmul:
        for (uint32_t i = 0; i < bits; i++)
            v ^= x >> i & 1 ? b << i : 0;

        return wrap (t, v);

    case q_mul_high:
        return wrap (t, issigned ? (uwide_t)(p * q_ >> bits)
                                 : (uwide_t)p * (uwide_t)q_ >> bits);

    case q_shl_sat:
        v = by ? x << by & all : x;

        return b < bits
                       && (issigned ? (wide_t)wrap (t, v) >> by == p
                                    : v >> by == x)
                   ? wrap (t, v)
               : issigned && p < 0 ? (uwide_t)typemin (t)
               : x                 ? (uwide_t)typemax (t)
                                   : 0;

    case q_abs:
        return wrap (t, p < 0 ? -(uwide_t)p : (uwide_t)p);

    case q_min:
    case q_max:
        return (issigned ? p < q_ : (uwide_t)p < (uwide_t)q_) == (q == q_min)
                   ? (uwide_t)p
                   : (uwide_t)q_;

    case q_likely:
    case q_unlikely:
        return a;

    default:
        break;
    }

    /* The others ask whether an operator has a result that fits.  */
    bool isadd = q == q_add_over || q == q_add_sat;
    stmt_t s = { .op = isadd                               ? o_add
                       : q == q_mul_over || q == q_mul_sat ? o_mul
                                                           : o_sub,
                 .check = x_checked };

    isover = !fold (&s, t, a, b, &v);

    if (q <= q_mul_over)
        return isover;

    if (q == q_mul_sat && isover)
        return issigned && (p < 0) != (q_ < 0) ? (uwide_t)typemin (t)
                                               : (uwide_t)typemax (t);

    /* A sum is too large, or too small if B leads there.  */
    return !isover                         ? v
           : isadd == (issigned && q_ < 0) ? (uwide_t)typemin (t)
                                           : (uwide_t)typemax (t);
}

void
computemath (const stmt_t *s, type_t t, const void *a, const void *b, void *to)
{
    eachfloat (
        t, real x; real y; memcpy (&x, a, sizeof x); memcpy (&y, b, sizeof y);

        /* A float as f64 has the same integers around it, and f32 the same
           root.  */
        switch (s->op) {
            case q_abs:
                x = (real)fabsf128 (x);
                break;
            case q_sign:
                x = (real)copysignf128 (x, y);
                break;
            case q_sqrt:
                x = (real)sqrt ((double)x);
                break;
            case q_floor:
                x = (real)floorf128 (x);
                break;
            case q_ceil:
                x = (real)ceilf128 (x);
                break;
            case q_trunc:
                x = (real)truncf128 (x);
                break;
            case q_round:
                x = (real)roundf128 (x);
                break;
            case q_even:
                x = (real)roundevenf128 (x);
                break;
        } memcpy (to, &x, T (t)->bits / 8));
}

void
compute (const stmt_t *s, type_t t, uwide_t a, uwide_t b, void *to)
{
    uwide_t v;

    if (!fold (s, t, a, b, &v))
        stopped (NULL, s);

    memcpy (to, &v,
            (s->op >= o_eq && s->op <= o_ge) || s->op == o_cmp
                ? 1
                : layout (t)->size);
}

void
computefloat (op_t op, type_t t, const void *a, const void *b, void *to)
{
    bool is = false;

    eachfloat (
        t, real x; real y; memcpy (&x, a, sizeof x); memcpy (&y, b, sizeof y);

        if (op <= o_rem) {
            real v = op == o_add   ? x + y
                     : op == o_sub ? x - y
                     : op == o_mul ? x * y
                     : op == o_div ? x / y
                                   : (real)fmodf128 (x, y);

            memcpy (to, &v, T (t)->bits / 8);
            return;
        }

        if (op == o_cmp) {
            *(char *)to = x < y ? 0 : x == y ? 1 : 2;
            return;
        }

        is = op == o_eq   ? x == y
             : op == o_ne ? x != y
             : op == o_lt ? x < y
             : op == o_le ? x <= y
             : op == o_gt ? x > y
                          : x >= y);
    memcpy (to, &is, 1);
}
