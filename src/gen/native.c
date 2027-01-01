/* native.c - The functions of the compiler: `__size`, `__clz`.

   Part of the Melo project, under the MIT License.
   SPDX-License-Identifier: MIT

   native.h has their types.  What a processor computes from numbers stays
   one statement, `s_math`, so every pass knows it.  */

#include "gen/gen.h"

/* Return 1 if two T are the same when their bytes are, and 2 if the first byte
   that differs also tells which one is less.  Return 0 for all others.  */
static uint32_t
plainness (type_t t)
{
    const typeinfo_t *x = layout (t);

    if (x->kind == t_refine || x->kind == t_array)
        return plainness (x->of);

    if (x->kind == t_bool || (x->kind == t_int && x->bits == 8 && !x->issigned))
        return 2;

    return x->kind == t_int || (x->kind == t_ptr && !isfat (t));
}

/* Return the bytes of V, a number, as a TO, which is another one of the same
   size or a larger integer.  */
static val_t
bitsof (val_t v, type_t to, uint32_t pos)
{
    const typeinfo_t *a = T (v.t), *b = T (to);
    bool isfloat = a->kind == t_float, ismade = b->kind == t_float;

    if (a->kind > t_float || a->kind < t_bool || b->kind > t_float
        || b->kind < t_int || a->bits > b->bits
        || (ismade && a->bits != b->bits))
        fail (pos, "`bits` is for two numbers of the same size");

    if (v.t == to)
        return v;

    type_t same = !isfloat || ismade ? to
                  : a->bits == 16    ? ty_u16
                  : a->bits == 32    ? ty_u32
                  : a->bits == 64    ? ty_u64
                                     : ty_u128;
    stmt_t s = { .kind = s_cast, .op = isfloat || ismade, .a = v.o };

    return castto (give (s, same, pos), to, pos);
}

/* Return the size of what the reference V leads to, or its alignment.  */
static val_t
extent (val_t v, bool issize, uint32_t pos)
{
    uint32_t p = deref (inplace (v, pos));
    const typeinfo_t *x = layout (placetype (p));

    if (x->kind == t_dyn)
        return tableword (p, issize ? 1 : 2, pos);

    uint32_t each_ = x->kind == t_str ? 1 : layout (x->of)->size;

    if (issize && isunsized (x->kind))
        return operate (o_mulw, lengthof (p, pos), number (ty_usize, each_),
                        ty_usize, pos);

    return number (ty_usize, issize             ? x->size
                             : x->kind == t_str ? 1
                                                : x->align);
}

/* Return TEXT as a constant.  */
static val_t
texted (const char *text)
{
    return constantof (c_text, symof (text), typeref (ty_str, false));
}

/* Read a T of a device at V[0], or write V[1] there.  Each access counts.  */
static val_t
device (bool isget, type_t t, const val_t *v, uint32_t pos)
{
    if (!isscalar (t) || isfat (t) || T (baseof (t))->kind == t_ref)
        fail (pos, "`%s` is for numbers and pointers",
              textof (D (g->called)->name));

    stmt_t s = { .kind = s_atomic,
                 .op = isget ? at_peek : at_poke,
                 .place = deref (inplace (v[0], pos)),
                 .a = isget ? 0 : v[1].o };

    if (isget)
        return give (s, t, pos);

    add (s, pos);

    return (val_t){ 0, ty_unit };
}

/* Call the atomic function Q with the values V.  */
static val_t
atomicof (enum native q, type_t t, type_t result, const val_t *v, uint32_t pos)
{
    enum atom op = q == q_fence ? at_fence : (enum atom) (q - q_load);

    if (op >= at_add && op <= at_max && T (t)->kind != t_int
        && !(op >= at_and && op <= at_xor && T (t)->kind == t_bool))
        fail (pos, "`%s` has no `%s`", typetext (t),
              textof (D (g->called)->name));

    if (op != at_fence
        && (layout (t)->size > target.atomic || !isscalar (t) || isfat (t)))
        fail (pos, "%s has no atomics of this type", target.name);

    /* The value or both stand between the address and the order.  */
    int n = op == at_load || op == at_fence ? 0 : op == at_cas ? 2 : 1;
    stmt_t s = { .kind = s_atomic,
                 .op = op,
                 .place = op == at_fence ? 0 : deref (inplace (v[0], pos)),
                 .a = n ? v[1].o : 0,
                 .b = n == 2 ? v[2].o : 0,
                 .list = operands (v + (op == at_fence ? 0 : n + 1), 1) };

    if (op != at_store && op != at_fence)
        return give (s, result, pos);

    add (s, pos);

    return (val_t){ 0, ty_unit };
}

/* Fail if the processor has no square root of a T.  */
static void
needsroot (type_t t, uint32_t pos)
{
    if (!target.hasroot || (t != ty_f32 && t != ty_f64))
        fail (pos, target.hasroot
                       ? "`__sqrt` is for f32 and f64"
                       : "this processor has no square roots; `when(root)` "
                         "asks for them");
}

/* Return the number that the function Q makes of the values V, which are
   T.  */
static val_t
mathof (enum native q, type_t t, type_t result, const val_t *v, uint32_t pos)
{
    const char *name = textof (D (g->called)->name);
    stmt_t s = { .kind = s_math, .op = q, .a = v[0].o, .b = v[1].o };

    if (q >= q_likely)
        return give (s, ty_bool, pos);

    /* A refinement would not hold for the result.  */
    if (T (t)->kind != (q < q_abs ? t_int : t_float)
        && !(q == q_abs && T (t)->kind == t_int))
        fail (pos, "`%s` is for %s, and not for `%s`", name,
              q < q_abs ? "integers" : "floats", typetext (t));

    if (q == q_sqrt)
        needsroot (t, pos);

    if ((q == q_bswap && T (t)->bits == 8)
        || (q == q_abs && T (t)->kind == t_int && !T (t)->issigned))
        return v[0];

    if (q >= q_pext && q <= q_mul_high && T (t)->bits > 64)
        fail (pos, "`%s` is for integers of up to 64 bits", name);

    if (q < q_add_over || q > q_mul_over)
        return give (s, result, pos);

    /* First whether it fits: then the emitter has both from one instruction. */
    val_t a = hold (v[0], pos), b = hold (v[1], pos), both[2];

    s.a = a.o;
    s.b = b.o;
    both[1] = give (s, ty_bool, pos);
    both[0] = operate ((op_t)(o_addw + (q - q_add_over)), a, b, t, pos);

    return make (result, 0, both, 2, pos);
}

/* Fail if Q is not for arrays of OF.  */
static void
needslanes (enum native q, type_t of, uint32_t pos)
{
    const typeinfo_t *x = T (of);
    bool isint = x->kind == t_int, isfloat = x->kind == t_float;
    bool isgood;

    switch (q)
    {
    case q_add:
    case q_sub:
    case q_mul:
    case q_div:
    case q_lt:
    case q_le:
    case q_gt:
    case q_ge:
    case q_neg:
    case q_min:
    case q_max:
    case q_sum:
    case q_product:
        isgood = isint || isfloat;
        break;
    case q_and:
    case q_or:
    case q_xor:
    case q_not:
        isgood = !isfloat;
        break;
    case q_eq:
    case q_ne:
    case q_least:
    case q_most:
    case q_pick:
    case q_shuffle:
        isgood = true;
        break;
    case q_mask:
        isgood = x->kind == t_bool;
        break;
    case q_abs:
        isgood = isfloat || x->issigned;
        break;
    case q_sqrt:
        needsroot (of, pos);
        isgood = true;
        break;
    case q_sign:
    case q_floor:
    case q_ceil:
    case q_trunc:
    case q_round:
    case q_even:
        isgood = isfloat;
        break;
    case q_rem:
    case q_shl:
    case q_shr:
    case q_add_wrap:
    case q_sub_wrap:
    case q_mul_wrap:
    case q_bswap:
    case q_bitrev:
    case q_rotl:
    case q_rotr:
    case q_add_sat:
    case q_sub_sat:
        isgood = isint;
        break;
    default:
        isgood = false;
    }

    if (!isgood)
        fail (pos, "`%s` is not for arrays of `%s`",
              textof (D (g->called)->name), typetext (of));
}

/* Return what Q makes of the arrays V, each number by itself or all
   together.  */
static val_t
lanes (enum native q, type_t result, const val_t *v, uint32_t pos)
{
    const char *name = textof (D (g->called)->name);
    type_t t = baseof (v[0].t), of, to, by;
    uint32_t n = lanesof (t, &of), m = lanesof (result, &to);
    stmt_t s = { .kind = s_lanes, .op = q, .a = v[0].o };

    if (!n)
        fail (pos, "`%s` is for arrays of up to %u numbers, and not for `%s`",
              name, mostlanes, typetext (v[0].t));

    bool isgood = true;

    if (q >= q_eq && q <= q_ge)
        isgood = to == ty_bool && m == n;
    else if (q == q_pick)
        isgood = of == ty_bool && m == n;
    else if (q == q_cast)
        isgood = m == n && of != ty_bool && to != ty_bool;
    else if (q == q_shuffle)
        isgood
            = to == of && lanesof (baseof (v[1].t), &by) == m && by == ty_usize;
    else if (q == q_mask)
        isgood = T (result)->kind == t_int && T (result)->bits >= n;
    else if (q >= q_sum && q <= q_most)
        isgood = result == of;

    if (!isgood)
        fail (pos, "`%s` cannot make `%s` of `%s`", name, typetext (result),
              typetext (v[0].t));

    if (q != q_cast)
        needslanes (q, of, pos);

    /* A division has to look at B twice.  */
    bool isint = T (of)->kind == t_int;
    bool isdivision = isint && (q == q_div || q == q_rem);
    val_t b = isdivision ? hold (v[1], pos) : v[1];

    if (isdivision)
    {
        val_t zero
            = give ((stmt_t){ .kind = s_fill, .a = number (of, 0).o }, t, pos);
        val_t is = give (
            (stmt_t){ .kind = s_lanes, .op = q_ne, .a = b.o, .b = zero.o },
            typearray (ty_bool, n), pos);

        ensurethat (give ((stmt_t){ .kind = s_lanes, .op = q_least, .a = is.o },
                          ty_bool, pos),
                    y_zero, 0, pos);
    }

    if (q == q_shl || q == q_shr)
    {
        b = hold (b, pos);
        ensurethat (
            operate (o_lt, b, number (ty_u32, T (of)->bits), ty_bool, pos),
            y_shift, 0, pos);
        b = castto (b, of, pos);
    }

    /* What does not fit into its type, or has no such number.  */
    bool isopen = q == q_shuffle
                  || (isint
                      && (q <= q_most
                          && (q >= q_sum || q == q_neg || q == q_abs
                              || (q >= q_add && q <= q_rem)))
                      && q != q_least && q != q_most);

    s.b = b.o;
    s.why = q == q_shuffle ? y_bound : y_over;
    s.check = isopen && g->mode != 2 ? x_checked : x_never;

    if (q == q_pick)
        s.list = operands (v + 2, 1);

    return give (s, result, pos);
}

val_t
callnative (decl_t d, type_t of, type_t result, val_t *v, uint32_t pos)
{
    static const val_t nothing = { 0, ty_unit };
    enum native q = (enum native)D (d)->native;
    type_t t = of ? baseof (of) : 0;
    uint32_t line, column;

    needsunsafe (d, "calling", pos);
    g->called = d;

    switch (q)
    {
    case q_size:
        return number (result, layout (of)->size);

    case q_align:
        return number (result, layout (of)->align);

    case q_size_val:
    case q_align_val:
        return extent (v[0], q == q_size_val, pos);

    case q_plain:
        return number (result, plainness (of));

    case q_needs_drop:
        return number (result, layout (of)->isdrop);

    case q_type_name:
        return texted (typetext (of));

    case q_type_id:
        return number (result, (wide_t)T (of)->hash);

    case q_file:
        return texted (fileat (pos, &line, &column)->path);

    case q_line:
    case q_column:
        fileat (pos, &line, &column);

        return number (result, q == q_line ? line : column);

    case q_peek:
    case q_poke:
        return device (q == q_peek, of, v, pos);

    case q_tag:
        if (T (t)->kind != t_enum)
            fail (pos, "only an enum has a tag");

        return castto (readtagof (deref (inplace (v[0], pos)), t, pos), result,
                       pos);

    case q_bits:
        return bitsof (coerce (v[0], baseof (v[0].t), pos), result, pos);

    case q_unset:
        if (T (t)->kind != t_array || T (T (t)->of)->kind != t_int)
            fail (pos, "`__unset` is for an array of integers");

        return moved (give (
            (stmt_t){ .kind = s_fill, .op = 1, .a = number (T (t)->of, 0).o },
            of, pos));

    case q_slice:
    case q_slice_mut:
        return make (result, 0, v, 2, pos);

    case q_text:
        /* A text is a slice of bytes, and only its type changes.  */
        return moved (castto (v[0], result, pos));

    case q_drop:
        if (T (of)->kind == t_slice)
            fail (pos, "this ends one value, and no slice");

        if (T (of)->kind == t_dyn)
            dropobject (v[0], pos);
        else if (layout (of)->isdrop)
            put (s_drop, pos)->place = deref (inplace (v[0], pos));

        return nothing;

    case q_copy:
        add ((stmt_t){ .kind = s_copy,
                       .a = v[0].o,
                       .b = v[1].o,
                       .list = operands (v + 2, 1) },
             pos);

        return nothing;

    case q_fill:
        add ((stmt_t){ .kind = s_copy,
                       .op = 1,
                       .a = v[1].o,
                       .b = v[0].o,
                       .list = operands (v + 2, 1) },
             pos);

        return nothing;

    case q_compare:
        return give ((stmt_t){ .kind = s_compare,
                               .a = v[0].o,
                               .b = v[1].o,
                               .list = operands (v + 2, 1) },
                     result, pos);

    case q_assume:
        add ((stmt_t){ .kind = s_assume, .a = v[0].o }, pos);

        return nothing;

    case q_cycles:
    case q_caller:
    case q_frame:
        return give ((stmt_t){ .kind = s_does, .op = q }, result, pos);

    case q_unreachable:
    case q_trap:
    case q_prefetch:
    case q_pause:
    case q_break:
        addcall ((stmt_t){ .kind = q == q_unreachable ? s_none : s_does,
                           .op = q,
                           .a = q == q_prefetch ? v[0].o : 0 },
                 result, pos);

        return (val_t){ 0, result };

    case q_lanes:
        if (T (t)->kind < t_bool || T (t)->kind > t_float)
            fail (pos, "`__lanes` is for numbers, and not for `%s`",
                  typetext (of));

        return number (result, vectorbytes () / layout (t)->size);

    default:
        if (q >= q_load && q <= q_fence)
            return atomicof (q, t, result, v, pos);

        if (q >= q_add || T (t)->kind == t_array)
            return lanes (q, result, v, pos);

        return mathof (q, of, result, v, pos);
    }
}
