/* native.c - The functions of the compiler: `__size`, `__clz`.

   Part of the LEM project, under the MIT License.
   SPDX-License-Identifier: MIT

   item/native.h has their types.  What a processor computes from numbers stays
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
    uint32_t p = deref (placeof (keep (v, pos)));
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
    if (T (t)->kind != (q < q_abs ? t_int : t_float))
        fail (pos, "`%s` is for %s, and not for `%s`", name,
              q < q_abs ? "integers" : "floats", typetext (t));

    if (q == q_sqrt && (!target.hasroot || (t != ty_f32 && t != ty_f64)))
        fail (pos, target.hasroot
                       ? "`__sqrt` is for f32 and f64"
                       : "this processor has no square roots; `when(root)` "
                         "asks for them");

    if (q == q_bswap && T (t)->bits == 8)
        return v[0];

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

val_t
callnative (decl_t d, type_t of, type_t result, val_t *v, uint32_t pos)
{
    static const val_t nothing = { 0, ty_unit };
    enum native q = (enum native)D (d)->native;
    type_t t = of ? baseof (of) : 0;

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

    case q_tag:
        if (T (t)->kind != t_enum)
            fail (pos, "only an enum has a tag");

        return castto (readtagof (deref (placeof (keep (v[0], pos))), t, pos),
                       result, pos);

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
            put (s_drop, pos)->place = deref (placeof (keep (v[0], pos)));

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
        return give ((stmt_t){ .kind = s_does, .op = q }, result, pos);

    case q_unreachable:
    case q_trap:
    case q_prefetch:
    case q_pause:
        addcall ((stmt_t){ .kind = q == q_unreachable ? s_none : s_does,
                           .op = q,
                           .a = q == q_prefetch ? v[0].o : 0 },
                 result, pos);

        return (val_t){ 0, result };

    default:
        return mathof (q, of, result, v, pos);
    }
}
