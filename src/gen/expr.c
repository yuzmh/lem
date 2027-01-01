/* expr.c - Constants, names and all other expressions.

   Part of the Melo project, under the MIT License.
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
    uint32_t *at = mapat (maps + m_consts, paired (d, t));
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
            *mapat (maps + m_consts, paired (d, t)) = 0;
            untrap (&trap);
            leave ();
        }

        *at = ~0u;
        b = blobof (x->c, of, &e);
        *mapat (maps + m_consts, paired (d, t)) = b;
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

    type_t t = isvariable (d) ? typeptr (D (d)->type, true)
                              : typeref (D (d)->type, false);

    M->haslinks |= layout (D (d)->type)->haslink;

    return constantof (c_static, d, t);
}

uint32_t
staticplace (decl_t d, uint32_t pos)
{
    if (D (d)->isextern)
        needsunsafe (d, "using", pos);
    else if (isvariable (d))
        needscap (bit (i_mem), "using a static with `mut`", pos);

    return deref (inplace (staticof (d), pos));
}

/* Return the argument in <> that the name N stands for, or NULL.  */
static const typeinfo_t *
argument (node_t n)
{
    int own = g->env.args ? nameat (g->env.names, identof (n)) : -1;

    return own < 0 ? NULL : T (itemof (g->env.args, own));
}

/* Return the value in PLACE for a WANT.  A `&mut` is only read where a `&` is
   enough, so that others can read next to it.  */
static val_t
loadas (uint32_t place, type_t want, uint32_t pos)
{
    const typeinfo_t *to = T (baseof (want));
    const typeinfo_t *from = T (baseof (placetype (place)));

    if (want && to->kind == t_ref && !to->ismut && from->kind == t_ref
        && from->ismut)
        return refto (deref (again (place)), false, pos);

    return loadfrom (place, pos);
}

/* Return the value of the path N.  */
static val_t
named (node_t n, type_t want)
{
    const tree_t *x = N (n);
    uint32_t l = findname (n);

    if (l)
        return loadas (namedby (l), want, x->pos);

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

/* A number of any size: its words of 32 bits, the lowest one first.  */
typedef vec (uint32_t) big_t;

/* Multiply B by M, and add A.  */
static void
times (big_t *b, uint32_t m, uint32_t a)
{
    uint64_t carry = a;

    for (uint32_t i = 0; i < b->n; i++)
    {
        carry += (uint64_t)b->at[i] * m;
        b->at[i] = (uint32_t)carry;
        carry >>= 32;
    }

    if (carry)
        push (b, carry);
}

/* Return how many bits B has.  */
static int
bitsin (const big_t *b)
{
    return b->n ? b->n * 32 - __builtin_clz (b->at[b->n - 1]) : 0;
}

/* Return bit I of B.  */
static uint32_t
bitof (const big_t *b, int i)
{
    return i < 0 ? 0 : b->at[i / 32] >> i % 32 & 1;
}

/* Return the decimal TEXT as the bits of a float of x86 with 80 bits, or of one
   with 128, rounded to even.  Not every system has a function for this.  */
static uwide_t
widefloat (const char *text, bool isquad)
{
    int digits = isquad ? 113 : 64, exponent = 0, shift = 0;
    big_t b = { 0 };
    bool isbehind = false, islost = false;

    for (; *text && (*text | 32) != 'e'; text++)
        if (*text == '.')
            isbehind = true;
        else
        {
            times (&b, 10, *text - '0');
            exponent -= isbehind;
        }

    if (*text)
    {
        long n = strtol (text + 1, NULL, 10);

        /* Far more than what gives infinity, or zero.  */
        exponent += n > 100000 ? 100000 : n < -100000 ? -100000 : n;
    }

    if (!b.n || exponent + (int)b.n * 10 < -5000)
        return 0;

    uwide_t infinite = (uwide_t)0x7fff << (isquad ? 112 : 64)
                       | (isquad ? 0 : (uwide_t)1 << 63);

    if (exponent > 5000)
        return infinite;

    for (int i = 0; i < exponent; i++)
        times (&b, 10, 0);

    /* Divide by ten as often as needed, with room for all bits and more.  */
    if (exponent < 0)
    {
        big_t high = { 0 };

        shift = (digits + 34 - exponent * 4) / 32 * 32;

        for (int i = 0; i < shift / 32; i++)
            push (&high, 0);

        pushall (&high, b.at, b.n);

        b = high;

        for (int i = 0; i < -exponent; i++)
        {
            uint64_t left = 0;

            for (uint32_t k = b.n; k--;)
            {
                left = left << 32 | b.at[k];
                b.at[k] = left / 10;
                left %= 10;
            }

            islost |= left != 0;

            while (b.n && !b.at[b.n - 1])
                b.n--;
        }
    }

    /* The first bit is 2 to the power of TOP.  Small numbers have fewer.  */
    int top = bitsin (&b) - 1 - shift;
    int power = top < -16382 ? -16382 : top;
    int last = power - digits + 1 + shift;
    uwide_t m = 0;

    for (int i = digits - 1; i >= 0; i--)
        m = m << 1 | (last + i < bitsin (&b) ? bitof (&b, last + i) : 0);

    for (int i = 0; i < last - 1 && !islost; i++)
        islost = i < bitsin (&b) && bitof (&b, i);

    bool ishalf = last > 0 && last - 1 < bitsin (&b) && bitof (&b, last - 1);

    if (ishalf && (islost || m & 1))
        m++;

    uwide_t one = (uwide_t)1 << (digits - 1);

    if (m >> digits)
        m >>= 1, power++;

    vecdrop (&b);

    if (power > 16383)
        return infinite;

    uwide_t biased = m & one ? power + 16383 : 0;

    return isquad ? biased << 112 | (m & (one - 1)) : biased << 64 | m;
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
        return widefloat (text, false);
    case ty_f128:
        return widefloat (text, true);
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

    uint32_t held = early (&itemof (x->a, 0), count);

    each (y, x->a)
    {
        type_t t = !istuple ? of : fits ? itemof (w->args, i_y) : 0;

        v[i_y] = exprto (y, t);
        types_[i_y] = v[i_y].t;

        if (!istuple)
            of = v[i_y].t;

        if (i_y < held)
            v[i_y] = hold (v[i_y], x->pos);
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
        return itemnamed (n, n_const) || itemnamed (n, n_struct);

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

    /* A trial can still find another type for it.  */
    if (!t || g->mode || !isclear (t) || !isfixed (n))
        return (val_t){ 0, 0 };

    if (T (t)->kind == t_slice && kind == n_array)
        t = typearray (T (t)->of, countof (N (n)->a));

    if (isunsized (T (t)->kind) || layout (t)->isdrop || layout (t)->hasatomic)
        return (val_t){ 0, 0 };

    M->haslinks |= layout (t)->haslink;

    return constantof (c_at, blobof (n, t, &g->env), typeref (t, false));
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
        return constantof (c_text, x->a, typeref (ty_str, false));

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

    case n_field:
    case n_index:
    case n_deref:
        return loadas (place (n), want, pos);

    case n_ref:
    {
        type_t of = want && T (want)->kind == t_ref ? T (want)->of : 0;

        uint8_t kind = N (x->a)->kind;

        /* No value is a text, a slice or an object, but a reference to another
           one becomes one of these.  They only tell the types in a list and
           those of a closure.  */
        if (of && isunsized (T (of)->kind) && kind != n_array
            && kind != n_repeat && (kind != n_closure || !T (of)->of))
            of = 0;

        if (!x->op)
        {
            val_t v = fixedref (x->a, of);

            if (v.t)
                return v;
        }

        bool isnew = kind != n_name && kind != n_field && kind != n_index
                     && kind != n_with && kind != n_deref;

        /* A variant, such as `None`, needs to know its enum.  */
        if (kind == n_name && of && T (baseof (of))->kind == t_enum
            && !findname (x->a))
            isnew = !itemat (x->a, &g->env, n_static);

        uint32_t p = isnew ? inplace (expr (x->a, of), pos) : place (x->a);

        /* What becomes an object only tells its type now.  */
        if (!of && !x->op)
        {
            val_t v = fixedref (x->a, placetype (p));

            if (v.t)
                return v;
        }

        if (of && T (placetype (p))->isopen && T (of)->kind == t_int)
            settype (placetype (p), of);
        else if (of && T (placetype (p))->kind == t_later)
            settle (placetype (p), of);

        return borrow (p, x->op, pos);
    }

    case n_range:
    {
        decl_t d = needrole (r_range, pos);
        type_t of
            = want && T (want)->decl == d ? itemof (T (want)->args, 0) : 0;

        val_t v[2];

        bounds (n, of, v);

        if (x->op)
            v[1] = binary (o_add, v[1], number (v[1].t, 1), pos);

        return make (typenamed (t_struct, d, listof (&v[0].t, 1)), 0, v, 2,
                     pos);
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
