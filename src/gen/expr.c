/* expr.c - Constants, names and all other expressions.

   Part of the LEM project, under the MIT License.
   SPDX-License-Identifier: MIT.  */

#include "gen/gen.h"
#include <stdlib.h>
#include <string.h>

/* Values.  */

/* Return the constant that is in blob B.  */
static val_t
constant (uint32_t b, type_t t)
{
    constant_t c = { .type = t };
    const void *at = blobs.at[b].at;

    if (isempty (t))
        return (val_t){ 0, t };

    const typeinfo_t *x = T (baseof (t));

    M->haslinks |= layout (t)->haslink;

    if (x->kind == t_ref && T (x->of)->kind == t_str)
    {
        addrs_t addrs = { 0 };

        findaddrs (t, at, 0, &addrs);
        c.kind = c_text;
        c.a = intern (addrs.at[0].to, T (addrs.at[0].type)->value);
        vecdrop (&addrs);
    }
    else if (isscalar (t) && x->kind != t_ref)
    {
        memcpy (&c.bits, at, layout (t)->size);

        if (x->kind == t_fn)
        {
            c.kind = c_fn;
            c.a = c.bits;
        }
    }
    else
    {
        c.kind = c_blob;
        c.a = b;
    }

    if (T (baseof (t))->kind == t_int)
        c.bits = wrap (baseof (t), c.bits);

    return (val_t){ addconst (M, c), t };
}

uint32_t
constvalue (decl_t d, type_t t)
{
    static map_t known;
    uint32_t *at = mapat (&known, (uint64_t)d << 32 | t);
    env_t e = envof (d, t, implargs (d, t));
    const tree_t *x = N (D (d)->node);
    type_t of = resolve (x->b, &e);
    uint32_t b = *at;

    if (b == ~0u)
        fail (x->pos, "the value of `%s` needs itself", textof (x->a));

    if (!b)
    {
        trap_t trap;

        if (layout (of)->isdrop || T (baseof (of))->kind == t_ptr)
            fail (x->pos, "a `%s` cannot be a constant", typetext (of));

        if (!trapped (&trap))
        {
            *mapat (&known, (uint64_t)d << 32 | t) = 0;
            untrap (&trap);
            leave ();
        }

        *at = ~0u;
        b = blobof (x->c, of, &e);
        *mapat (&known, (uint64_t)d << 32 | t) = b;
        untrap (&trap);
    }

    return b;
}

val_t
ownconst (decl_t d, type_t t, uint32_t pos)
{
    env_t e = envof (d, t, implargs (d, t));
    type_t of = resolve (N (D (d)->node)->b, &e);

    needs (g->env.feats, T (of)->feats, pos);
    mention (d, pos);

    return constant (constvalue (d, t), of);
}

/* Return the address of the static D.  */
static val_t
staticof (decl_t d)
{
    valueof (d);

    /* Another language can change its own at any time.  */
    type_t t = D (d)->isextern ? typeptr (D (d)->type, true)
                               : typeref (D (d)->type, false);
    constant_t c = { .type = t, .kind = c_static, .a = d };

    M->haslinks |= layout (D (d)->type)->haslink;

    return (val_t){ addconst (M, c), t };
}

uint32_t
staticplace (decl_t d, uint32_t pos)
{
    if (D (d)->isextern)
        needsunsafe (d, "using", pos);

    return deref (placeof (keep (staticof (d), pos)));
}

/* Return the argument in <> that the name N stands for, or NULL.  */
static const typeinfo_t *
argument (node_t n)
{
    const tree_t *x = N (n);

    int own = x->kind == n_name && !x->c && g->env.args
                  ? nameat (g->env.names, x->a)
                  : -1;

    return own < 0 ? NULL : T (itemof (g->env.args, own));
}

/* Return the value of the path N.  */
static val_t
named (node_t n, type_t want)
{
    const tree_t *x = N (n);
    uint32_t l = findname (n);

    if (l)
        return loadfrom (placeof (l), x->pos);

    const typeinfo_t *t = argument (n);

    if (t)
    {
        if (t->kind != t_value)
            fail (x->pos, "`%s` is a type", textof (x->a));

        return number (t->of, t->value);
    }

    sym_t rest = 0;
    decl_t d = pathof (n, &g->env, &rest, NULL);

    if (!rest && d && D (d)->kind == n_const)
    {
        uint32_t b = valueof (d);

        needs (g->env.feats, T (D (d)->type)->feats, x->pos);

        return constant (b, D (d)->type);
    }

    if (!rest && d && D (d)->kind == n_static)
        return loadfrom (staticplace (d, x->pos), x->pos);

    return apply (n, 0, false, false, want, x->pos);
}

/* Return the text of a float as the bits of the type T.  */
static uwide_t
floatbits (const char *text, type_t t)
{
    uwide_t bits = 0;

    union
    {
        _Float16 f16;
        float f32;
        double f64;
        long double f80;
        _Float128 f128;
    } v;

    switch (t)
    {
    case ty_f16:
        v.f16 = (_Float16)strtod (text, NULL);
        break;
    case ty_f32:
        v.f32 = strtof (text, NULL);
        break;
    case ty_f64:
        v.f64 = strtod (text, NULL);
        break;
    case ty_f80:
        v.f80 = strtold (text, NULL);
        break;
    case ty_f128:
        v.f128 = strtof128 (text, NULL);
        break;
    }

    memcpy (&bits, &v, T (t)->bits / 8);

    return bits;
}

/* Return the number N as a T, if this is possible.  */
static val_t
numeral (node_t n, type_t want)
{
    const tree_t *x = N (n);
    bool isint = x->kind == n_int;
    type_t t = x->b ? typeby (x->b) : want ? baseof (want) : 0;

    if (x->b && (!t || T (t)->kind != (isint ? t_int : t_float)))
        fail (x->pos, "there is no such type for a number");

    if (!t || T (t)->kind != (isint ? t_int : t_float))
        t = isint ? typeopen () : ty_f64;

    if (!isint)
        return (val_t){ addbits (M, t, floatbits (textof (x->a), t)), t };

    uwide_t v = ints.at[x->a];

    if (T (t)->isopen)
        return opennumber (t, v, x->pos);

    unsigned bits = T (t)->bits - T (t)->issigned;

    if (bits < 128 && v >> bits)
        fail (x->pos, "this number is not a `%s`", typetext (t));

    return number (t, v);
}

/* Return a list of values, a tuple or an array.  */
static val_t
several (node_t n, type_t want)
{
    const tree_t *x = N (n);
    uint32_t count = countof (x->a), types_[count + 1];
    val_t v[count + 1];
    bool istuple = x->kind == n_tuple;
    const typeinfo_t *w = T (baseof (want));
    bool fits = istuple ? w->kind == t_tuple && countof (w->args) == count
                        : w->kind == t_array || w->kind == t_slice;
    type_t of = !istuple && fits ? w->of : 0;

    if (!count && istuple)
        return (val_t){ 0, ty_unit };

    for (uint32_t i = 0; i < count; i++)
    {
        type_t t = !fits ? 0 : istuple ? itemof (w->args, i) : of;

        if (!istuple && i)
            t = of;

        v[i] = expr (itemof (x->a, i), t);
        v[i] = coerce (v[i], t, pos_ (itemof (x->a, i)));
        types_[i] = v[i].t;

        if (!istuple)
            of = v[i].t;

        v[i] = holdbefore (v[i], &itemof (x->a, i + 1), count - i - 1, x->pos);
    }

    if (!istuple && !of)
        fail (x->pos, "nothing tells the type of this empty array");

    type_t t
        = istuple ? typetuple (listof (types_, count)) : typearray (of, count);

    layout (t);

    return make (t, 0, v, count, x->pos);
}

/* Return whether the value of N does not depend on anything that runs.  */
static bool
isfixed (node_t n)
{
    const tree_t *x = N (n);
    list_t parts = 0;

    switch (x->kind)
    {
    case n_int:
    case n_float:
    case n_text:
    case n_bool:
        return true;

    case n_un:
        return x->op == o_neg && isfixed (x->a);

    case n_init:
        return x->a && isfixed (x->b);

    case n_ref:
        return !x->op && isfixed (x->a);

    case n_name:
    {
        sym_t rest;
        decl_t d = findname (n) ? 0 : pathof (n, &g->env, &rest, NULL);

        return d && !rest && D (d)->kind == n_const;
    }

    case n_new:
        parts = x->b;
        break;

    case n_tuple:
    case n_array:
        parts = x->a;
        break;

    default:
        return false;
    }

    each (y, parts)
        if (!isfixed (y))
            return false;

    return true;
}

/* Return a reference to the value N, which is a T, or 0 for no value.  If it is
   known, it lives as long as the program.  */
static val_t
fixedref (node_t n, type_t t)
{
    uint8_t kind = N (n)->kind;

    if (!t || g->mode || !isfixed (n))
        return (val_t){ 0, 0 };

    if (T (t)->kind == t_slice && kind == n_array)
        t = typearray (T (t)->of, countof (N (n)->a));

    if (isunsized (T (t)->kind) || layout (t)->isdrop || layout (t)->hasatomic)
        return (val_t){ 0, 0 };

    type_t to = typeref (t, false);
    constant_t c = { .type = to, .kind = c_at, .a = blobof (n, t, &g->env) };

    M->haslinks |= layout (t)->haslink;

    return (val_t){ addconst (M, c), to };
}

/* Return the value of N, of which `expr` has still to look at the type.  */
static val_t
value (node_t n, type_t want)
{
    const tree_t *x = N (n);
    uint32_t pos = x->pos;

    switch (x->kind)
    {
    case n_int:
    case n_float:
        return numeral (n, want);

    case n_bool:
        return number (ty_bool, x->a);

    case n_text:
    {
        type_t t = typeref (ty_str, false);

        return (val_t){
            addconst (M, (constant_t){ .type = t, .kind = c_text, .a = x->a }),
            t
        };
    }

    case n_name:
        return named (n, want);

    case n_un:
        return negate (n, want);

    case n_bin:
        return operator (n, want);

    case n_set:
        return set (n);

    case n_cast:
        return cast (n);

    case n_call:
        return apply (x->a, x->b, true, false, want, pos);

    case n_new:
        return apply (x->a, x->b, true, true, want, pos);

    case n_method:
        return callmethod (n, want);

    case n_closure:
    {
        type_t t = baseof (want);

        if (T (t)->kind == t_dyn && T (t)->of)
            t = T (t)->of;

        return closure (n, T (t)->kind == t_fn ? T (t)->args : 0, pos);
    }

    case n_macro:
        return macro (n, want);

    case n_quote:
        return quote (n);

    case n_splice:
        fail (pos, "`$` only has a meaning in a quotation");

    case n_field:
    case n_index:
    case n_deref:
        return loadfrom (place (n), pos);

    case n_ref:
    {
        type_t of = want && T (want)->kind == t_ref ? T (want)->of : 0;

        if (of && T (of)->kind == t_dyn
            && (N (x->a)->kind != n_closure || !T (of)->of))
            of = 0;

        if (!x->op)
        {
            val_t v = fixedref (x->a, of);

            if (v.t)
                return v;
        }

        uint8_t kind = N (x->a)->kind;
        bool isnew = kind == n_array || kind == n_repeat || kind == n_int
                     || kind == n_float || kind == n_tuple || kind == n_new
                     || kind == n_call || kind == n_macro || kind == n_closure;

        /* A variant, such as `None`, needs to know its enum.  */
        if (kind == n_name && of && T (baseof (of))->kind == t_enum
            && !findname (x->a))
        {
            sym_t rest;
            decl_t d = pathof (x->a, &g->env, &rest, NULL);

            isnew = !d || rest || D (d)->kind != n_static;
        }

        uint32_t p
            = isnew ? placeof (keep (expr (x->a, of), pos)) : place (x->a);

        if (of && T (placetype (p))->isopen && T (of)->kind == t_int)
            settype (placetype (p), of);
        else if (of && T (placetype (p))->kind == t_later)
            settle (placetype (p), of);

        if (x->op)
        {
            needsmut (p, pos);
            guard (p, true, pos);
        }

        return refto (p, x->op, pos);
    }

    case n_range:
    {
        type_t of = want && T (want)->kind == t_range ? T (want)->of : 0;

        if (x->op)
            fail (pos, "`..=` only is for loops and patterns");

        needs (g->env.feats, bit (i_range), pos);

        bool islate = !of && isopen (x->a) && !isopen (x->b);
        val_t v[2];

        if (islate)
        {
            v[1] = expr (x->b, 0);
            v[0] = expr (x->a, baseof (v[1].t));
        }
        else
        {
            v[0] = hold (expr (x->a, of), pos);
            v[1] = expr (x->b, of ? of : baseof (v[0].t));
        }

        for (int i = 0; i < 2; i++)
            v[i] = coerce (v[i], of ? of : baseof (v[0].t), pos);

        if (T (v[0].t)->kind != t_int)
            fail (pos, "a range has integers");

        return make (typerange (v[0].t), 0, v, 2, pos);
    }

    case n_tuple:
    case n_array:
        return several (n, want);

    case n_repeat:
    {
        const typeinfo_t *w = T (baseof (want));
        val_t v
            = expr (x->a, w->kind == t_array || w->kind == t_slice ? w->of : 0);

        if (w->kind == t_array || w->kind == t_slice)
            v = coerce (v, w->of, pos);

        const typeinfo_t *a = argument (x->b);
        uint64_t n_ = a ? a->value : numberof (x->b, ty_usize, &g->env);

        type_t t = typearray (v.t, n_);

        /* A constant is a new value each time that somebody names it.  */
        if (!layout (v.t)->iscopy && kindof (v.o) != v_const)
            fail (pos,
                  "`%s` cannot be copied into all elements, but a `const` can",
                  typetext (v.t));

        layout (t);

        val_t all = give ((stmt_t){ .kind = s_fill, .a = v.o }, t, pos);

        return loadfrom (indexof (all.o), pos);
    }

    case n_block:
        return block (n, want);

    case n_with:
        return with (n, want, NULL);

    case n_let:
        let (n);
        return (val_t){ 0, ty_unit };

    case n_if:
        return choose (n, want);

    case n_match:
        return match (n, want);

    case n_while:
        return whileloop (n);

    case n_loop:
        return endless (n, want);

    case n_for:
        return forloop (n);

    case n_try:
        return attempt (n);

    case n_break:
    case n_continue:
        return leave_ (n);

    case n_yield:
        return yield (n);

    case n_return:
    {
        type_t t = M->locals.at[0].type;

        g->returned = x->a;
        leavewith (x->a ? expr (x->a, t) : (val_t){ 0, ty_unit }, pos);

        return (val_t){ 0, ty_never };
    }

    case n_is:
        fail (pos, "`let` as a condition belongs into `if`, `while` or an "
                   "arm");
    }

    fail (pos, "this is not a value");
}

val_t
expr (node_t n, type_t want)
{
    uint8_t kind = N (n)->kind;

    here = pos_ (n);
    g->node = kind == n_call || kind == n_new || kind == n_name ? n : 0;

    val_t v = value (n, want);

    v.t = real (v.t);

    /* This also finds types that nobody wrote here.  */
    needs (g->env.feats, T (v.t)->feats, pos_ (n));

    return v;
}
