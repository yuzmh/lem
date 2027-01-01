/* calc.c - Computes with numbers in the compiler.

   Part of the Melo project, under the MIT License.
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

/* Functions of math for the widest float.  Only one library for C has these. */

/* Return X with the sign of Y.  */
static f128_t
signof (f128_t x, f128_t y)
{
    return __builtin_signbit (x) != __builtin_signbit (y) ? -x : x;
}

/* Return the whole number that Q asks for, which is next to X.  In line, clang
   would convert an f16 at once, by a function that macOS lacks.  */
static __attribute__ ((noinline)) f128_t
whole (int q, f128_t x)
{
    /* From here on all are whole, and so are infinity and what is no
       number.  */
    f128_t most = (f128_t)((uwide_t)1 << 112);

    if (!(x < most && x > -most))
        return x;

    wide_t n = (wide_t)x;
    f128_t rest = x - (f128_t)n, half = rest < 0 ? -rest : rest;

    if ((q == q_floor && rest < 0) || (q == q_round && half >= 0.5 && rest < 0)
        || (q == q_even && rest < 0 && (half > 0.5 || (half == 0.5 && n & 1))))
        n--;
    else if ((q == q_ceil && rest > 0)
             || (q == q_round && half >= 0.5 && rest > 0)
             || (q == q_even && rest > 0
                 && (half > 0.5 || (half == 0.5 && n & 1))))
        n++;

    return signof ((f128_t)n, x);
}

/* Return what is left of X after the whole times of Y, which is exact.  */
static f128_t
leftof (f128_t x, f128_t y)
{
    f128_t a = signof (x, 1), b = signof (y, 1);

    if (!(a - a == 0) || !(b > 0))
        return (x * y) / (x * y);

    /* Half of infinity would never be less.  */
    if (b - b != 0)
        return x;

    f128_t step = b;

    while (step <= a / 2)
        step *= 2;

    for (; step >= b; step /= 2)
        if (a >= step)
            a -= step;

    return signof (a, x);
}

void
computemath (const stmt_t *s, type_t t, const void *a, const void *b, void *to)
{
    eachfloat (t, real x; real y; memcpy (&x, a, sizeof x);
               memcpy (&y, b, sizeof y);

               /* A float as f64 has the same integers around it, and f32 the
                  same root.  */
               if (s->op == q_abs) x = (real)signof (x, 1);
               else if (s->op == q_sign) x = (real)signof (x, y);
               else if (s->op == q_sqrt) x = (real)sqrt ((double)x);
               else if (s->op >= q_floor && s->op <= q_even) x
               = (real)whole (s->op, x);

               memcpy (to, &x, T (t)->bits / 8));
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
                                   : (real)leftof (x, y);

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

uwide_t
numberat (type_t t, const void *at)
{
    uwide_t v = 0;

    memcpy (&v, at, layout (t)->size);

    return T (t)->kind == t_int ? wrap (t, v) : v;
}

void
castnumber (type_t from, type_t t, const void *at, void *to)
{
    const typeinfo_t *a = T (from), *b = T (t);
    bool isfloat = a->kind == t_float;
    uwide_t x = isfloat ? 0 : numberat (from, at);
    f128_t v = 0;

    if (isfloat)
        eachfloat (from, real y; memcpy (&y, at, sizeof y); v = y);

    if (b->kind == t_float && isfloat)
    {
        eachfloat (t, real y = (real)v; memcpy (to, &y, b->bits / 8));
    }
    else if (b->kind == t_float)
    {
        /* Directly, so that it is rounded once.  Only an f16 goes through a
           double, which has all integers that are not too large for it: not
           each system has that conversion.  */
#define toreal(x) (sizeof (real) == 2 ? (real)(double)(x) : (real)(x))
        eachfloat (t, real y = a->issigned ? toreal ((wide_t)x) : toreal (x);
                   memcpy (to, &y, b->bits / 8));
#undef toreal
    }
    else
    {
        /* What does not fit becomes the next number that does.  */
        wide_t low = typemin (t), high = typemax (t);

        if (isfloat)
            x = v != v              ? 0
                : v <= (f128_t)low  ? (uwide_t)low
                : v >= (f128_t)high ? (uwide_t)high
                : v < 0             ? (uwide_t)(wide_t)v
                                    : (uwide_t)v;

        memcpy (to, &x, layout (t)->size);
    }
}
