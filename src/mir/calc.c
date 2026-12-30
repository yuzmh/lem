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

/* Return the rest of X / Y, with the sign of X.  */
static _Float128
rest (_Float128 x, _Float128 y)
{
    return fmodf128 (x, y);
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
                                   : (real)rest (x, y);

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
