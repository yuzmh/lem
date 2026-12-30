/* op.c - Operators, and changes of types.

   Part of the LEM project, under the MIT License.
   SPDX-License-Identifier: MIT.  */

#include "gen/gen.h"

/* Changes of types.  */

val_t
coerce (val_t v, type_t want, uint32_t pos)
{
    v.t = real (v.t);
    want = real (want);

    if (v.t == want || !want)
        return v;

    /* The first use of a number without a type gives it one.  */
    if (T (v.t)->isopen && T (baseof (want))->kind == t_int)
    {
        settype (v.t, baseof (want));
        v.t = baseof (want);

        return coerce (v, want, pos);
    }

    if (T (want)->isopen && T (v.t)->kind == t_int)
    {
        settype (want, v.t);

        return v;
    }

    if (v.t == ty_never)
        return (val_t){ 0, want };

    const typeinfo_t *to = T (want), *from = T (v.t);

    /* A value forgets its refinement, but what it tells stays known.  */
    if (from->kind == t_refine)
    {
        if (kindof (v.o) != v_const && g->mode != 2)
        {
            uint32_t l = keep (v, pos);

            M->locals.at[l].type = from->of;
            refined (v.t, l, 2, pos);
            v.o = opnd (v_copy, placeof (l));
        }

        v.t = layout (v.t)->of;

        return coerce (v, want, pos);
    }

    if (to->kind == t_refine)
    {
        v = coerce (v, layout (want)->of, pos);

        uint32_t l = keep (v, pos);

        refined (want, l, 1, pos);

        return (val_t){ opnd (v_copy, placeof (l)), want };
    }

    if (from->kind == t_ref && to->kind == t_ref && (from->ismut || !to->ismut))
    {
        const typeinfo_t *x = T (from->of), *y = T (to->of);

        if (from->of == to->of)
        {
            uint32_t l = keep (v, pos);

            return refto (deref (placeof (l)), false, pos);
        }

        if (x->kind == t_array && y->kind == t_slice && x->of == y->of)
        {
            uint32_t l = temp (want, pos), dst = placeof (l);
            stmt_t *s = put (s_cast, pos);

            s->dst = dst;
            s->a = v.o;

            return (val_t){ opnd (v_move, placeof (l)), want };
        }

        if (toobject (&v, want, pos))
            return v;

        /* What is behind `*x` can stand for it.  */
        if (x->kind != t_ref && methodfor (baseof (from->of), r_deref))
        {
            uint32_t p = through (deref (placeof (keep (v, pos))), pos);

            if (to->ismut)
                needsmut (p, pos);

            return coerce (refto (p, to->ismut, pos), want, pos);
        }

        /* A reference to a reference can be read through both.  */
        if (x->kind == t_ref && !to->ismut)
        {
            uint32_t p = deref (deref (placeof (keep (v, pos))));

            return coerce (refto (p, false, pos), want, pos);
        }
    }

    /* A pointer that can write also reads.  */
    if (from->kind == t_ptr && to->kind == t_ptr && from->of == to->of
        && !to->ismut)
    {
        uint32_t l = temp (want, pos), dst = placeof (l);
        stmt_t *s = put (s_cast, pos);

        s->dst = dst;
        s->a = v.o;

        return (val_t){ opnd (v_copy, placeof (l)), want };
    }

    if (to->kind == t_fn && tofn (&v, want, pos))
        return v;

    if (from->kind == t_gen && to->kind == t_gen)
        fail (pos,
              "each generator has a type of its own; write `<G: %s>` and "
              "use `G` for the parameter",
              typetext (want));

    fail (pos, "expected `%s`, but this is `%s`", typetext (want),
          typetext (v.t));
}

val_t
exprto (node_t n, type_t want)
{
    return coerce (expr (n, want), want, pos_ (n));
}

/* Operators.  */

/* Add DST = A op B and return DST.  */
val_t
operate (op_t op, val_t a, val_t b, type_t t, uint32_t pos)
{
    uint32_t l = temp (t, pos), dst = placeof (l);
    stmt_t *s = put (s_bin, pos);

    s->op = op;
    s->dst = dst;
    s->a = a.o;
    s->b = b.o;

    return (val_t){ opnd (v_copy, placeof (l)), t };
}

/* End the program unless V holds, and say TEXT if that is not 0.  */
void
ensurethat (val_t v, uint8_t why, opnd_t text, uint32_t pos)
{
    stmt_t *s = put (s_check, pos);

    s->a = v.o;
    s->b = text;
    s->why = why;
    s->check = g->mode == 2 ? x_never : x_open;
}

val_t
binary (op_t op, val_t a, val_t b, uint32_t pos)
{
    static const char *const signs[]
        = { "+",  "-", "*",  "/", "%",  "&",  "|",  "^",  "<<",  ">>", "==",
            "!=", "<", "<=", ">", ">=", "+%", "-%", "*%", "<=>", "&&", "||" };
    bool iscompare = op >= o_eq && op <= o_ge;
    bool isshift = op == o_shl || op == o_shr;

    if (a.t == ty_never || b.t == ty_never)
        return (val_t){ 0, iscompare ? ty_bool : ty_never };

    if (a.t == ty_tree && b.t == ty_tree && op == o_add)
        return jointrees (a, b, pos);

    a = coerce (a, baseof (a.t), pos);
    b = coerce (b, baseof (b.t), pos);

    /* What is behind two references is compared, and not where they lead to. */
    while ((iscompare || op == o_cmp) && T (a.t)->kind == t_ref
           && T (b.t)->kind == t_ref && !isunsized (T (T (a.t)->of)->kind)
           && !isunsized (T (T (b.t)->of)->kind) && layout (T (a.t)->of)->iscopy
           && layout (T (b.t)->of)->iscopy)
    {
        a = loadfrom (deref (placeof (keep (a, pos))), pos);
        b = loadfrom (deref (placeof (keep (b, pos))), pos);
        a = coerce (a, baseof (a.t), pos);
        b = coerce (b, baseof (b.t), pos);
    }

    if (op == o_shl || op == o_shr)
        a.t = fixed (a.t);

    if (T (a.t)->isopen && T (b.t)->kind == t_int)
        a = coerce (a, b.t, pos);
    else if (T (b.t)->isopen && T (a.t)->kind == t_int)
        b = coerce (b, a.t, pos);

    const typeinfo_t *t = T (a.t);
    bool isint = t->kind == t_int, isfloat = t->kind == t_float;

    if (isshift && isint && b.t == ty_u32 && a.t != ty_u32)
        ;
    else if (a.t != b.t)
        fail (pos, "the operands of `%s` are `%s` and `%s`", signs[op],
              typetext (a.t), typetext (b.t));

    bool isenum = t->kind == t_enum && (op == o_eq || op == o_ne);

    if (isenum)
        each (x, layout (a.t)->fields)
            isenum &= !countof (T (x)->args);

    bool isorder = op == o_cmp;
    bool good = isorder     ? isint || isfloat || t->kind == t_bool
                                  || (t->kind == t_ptr && !isfat (a.t))
                : iscompare ? isint || isfloat || isenum
                                  || ((t->kind == t_bool || t->kind == t_ptr)
                                      && (op == o_eq || op == o_ne))
                : op >= o_and && op <= o_xor ? isint || t->kind == t_bool
                : op <= o_rem                ? isint || isfloat
                                             : isint;

    if (!good)
        fail (pos, "`%s` has no operator `%s`", typetext (a.t), signs[op]);

    if (isenum)
    {
        val_t sides[2] = { a, b };

        for (int i = 0; i < 2; i++)
        {
            uint32_t l = keep (sides[i], pos), from = placeof (l);
            uint32_t to = temp (tagof (a.t), pos), dst = placeof (to);
            stmt_t *s = put (s_tag, pos);

            s->dst = dst;
            s->place = from;
            sides[i] = (val_t){ opnd (v_copy, placeof (to)), tagof (a.t) };
        }

        return operate (op, sides[0], sides[1], ty_bool, pos);
    }

    if (isorder)
        return operate (op, a, b, ordering (pos), pos);

    if (isshift)
    {
        val_t bits = number (b.t, t->bits);

        ensurethat (operate (o_lt, b, bits, ty_bool, pos), y_shift, 0, pos);

        if (b.t != a.t)
        {
            uint32_t l = temp (a.t, pos), dst = placeof (l);
            stmt_t *s = put (s_cast, pos);

            s->dst = dst;
            s->a = b.o;
            b = (val_t){ opnd (v_copy, placeof (l)), a.t };
        }
    }

    if (isint && (op == o_div || op == o_rem))
        ensurethat (operate (o_ne, b, number (b.t, 0), ty_bool, pos), y_zero, 0,
                    pos);

    /* Processors have no instruction for this.  The numbers of 64 bits hold
       every remainder of smaller ones.  */
    if (isfloat && op == o_rem && t->bits <= 64)
    {
        val_t sides[] = { castto (a, ty_f64, pos), castto (b, ty_f64, pos) };
        inst_t f = instof (needrole (r_rem, pos), 0, 0);

        return castto (callinst (f, sides, 2, pos), a.t, pos);
    }

    val_t v = operate (op, a, b, iscompare ? ty_bool : a.t, pos);
    stmt_t *s
        = M->blocks.at[g->cur].stmts.at + M->blocks.at[g->cur].stmts.n - 1;

    if (isint && g->mode != 2
        && (op <= o_mul || ((op == o_div || op == o_rem) && t->issigned)))
    {
        s->check = x_open;
        s->why = y_over;
    }

    return v;
}

/* Return the value of `a && b`, `a || b` or `!a` as a bool in a local.  */
static val_t
logic (node_t n)
{
    uint32_t pos = pos_ (n), yes = addblock (M), no = addblock (M);
    uint32_t end = addblock (M), l = temp (ty_bool, pos);

    cond (n, yes, no);
    g->cur = yes;
    storeto (placeof (l), number (ty_bool, 1), pos);
    jump (end);
    g->cur = no;
    storeto (placeof (l), number (ty_bool, 0), pos);
    jump (end);
    g->cur = end;

    return (val_t){ opnd (v_copy, placeof (l)), ty_bool };
}

void
cond (node_t n, uint32_t yes, uint32_t no)
{
    const tree_t *x = N (n);

    if (x->kind == n_bin && (x->op == o_both || x->op == o_either))
    {
        uint32_t half = addblock (M);

        if (x->op == o_both)
            cond (x->a, half, no);
        else
            cond (x->a, yes, half);

        g->cur = half;
        cond (x->b, yes, no);
    }
    else if (x->kind == n_un && x->op == o_not)
        cond (x->a, no, yes);
    else if (x->kind == n_is)
    {
        uint32_t p = place (x->b);

        test (x->a, again (p), no);

        bool ismoved = ismoving (x->a, placetype (p));

        if (ismoved)
        {
            uint32_t l = keep (loadfrom (p, x->pos), x->pos);

            M->locals.at[l].isapart = true;
            p = placeof (l);
        }

        bindall (x->a, p, ismoved);
        jump (yes);
    }
    else
        branch (exprto (n, ty_bool), yes, no);
}

/* Return the function that the operator OP calls for a T, or 0.  */
static decl_t
operatorof (op_t op, type_t t)
{
    uint8_t kind = T (t)->kind;

    /* Numbers do this themselves.  */
    if (kind <= t_ref || kind == t_ptr)
        return 0;

    bool isequal = op == o_eq || op == o_ne;
    decl_t d = methodfor (t, isequal                    ? o_eq
                             : op >= o_lt && op <= o_ge ? o_cmp
                                                        : op);

    /* Without a function for `==`, that for the order will do.  */
    if (!d && isequal)
        d = methodfor (t, o_cmp);

    return d;
}

/* Return OP for the T in PLACE and the tree RIGHT, or a value without a type if
   no function does this.  */
val_t
overloaded (op_t op, uint32_t p, node_t right, type_t want, uint32_t pos)
{
    type_t t = baseof (placetype (p));
    bool isref = T (t)->kind == t_ref;

    if (isref)
        t = baseof (T (t)->of);

    decl_t d = operatorof (op, t);

    if (!d)
        return (val_t){ 0, 0 };

    if (isref)
        p = deref (p);

    list_t params = N (D (d)->node)->c;
    bool isorder = D (d)->trait == roleof (o_cmp);
    bool iscompare = isorder || D (d)->trait == roleof (o_eq);

    if (countof (params) != (right ? 2 : 1))
        fail (pos, "`%s` has the wrong number of parameters for an operator",
              declpath (d));

    /* Comparisons only borrow what they get.  */
    if (iscompare && !isref && N (N (itemof (params, 1))->b)->kind == n_ref)
        right = addnode (n_ref, 0, pos, right, 0, 0, 0);

    val_t v = call (d, t, 0, p, right ? listof (&right, 1) : 0,
                    iscompare ? 0 : want, pos);

    if (!iscompare || op == o_cmp || op == o_eq)
        if (!isorder || op == o_cmp)
            return v;

    if (isorder)
    {
        /* The numbers of Less, Same and Greater are 0, 1 and 2.  */
        uint32_t from = placeof (keep (v, pos)), l = temp (ty_u8, pos);
        uint32_t dst = placeof (l);
        stmt_t *s = put (s_tag, pos);

        s->dst = dst;
        s->place = from;

        return operate (op, (val_t){ opnd (v_copy, placeof (l)), ty_u8 },
                        number (ty_u8, 1), ty_bool, pos);
    }

    uint32_t l = temp (ty_bool, pos), dst = placeof (l);
    stmt_t *s = put (s_un, pos);

    s->op = o_not;
    s->dst = dst;
    s->a = v.o;

    return (val_t){ opnd (v_copy, placeof (l)), ty_bool };
}

/* Return whether N names a place, which an operator need not move.  */
static bool
isplace (node_t n)
{
    uint8_t kind = N (n)->kind;

    return kind == n_field || kind == n_index || kind == n_deref
           || (kind == n_name && findname (n));
}

/* Return the value of the operator N.  */
val_t
operator (node_t n, type_t want)
{
    const tree_t *x = N (n);
    bool iscompare = x->op >= o_eq && x->op <= o_ge;
    val_t a, b;

    if (x->op == o_both || x->op == o_either)
        return logic (n);

    if (iscompare)
        want = 0;

    /* A number without a type gets that of the other side.  */
    if (isopen (x->a) && !isopen (x->b))
    {
        b = expr (x->b, want);
        a = expr (x->a, baseof (b.t));
    }
    else
    {
        bool isshift = x->op == o_shl || x->op == o_shr;
        uint32_t p = 0;

        if (isplace (x->a))
            p = place (x->a);
        else
        {
            a = expr (x->a, want);

            uint8_t kind = T (baseof (a.t))->kind;

            if (kind > t_float && kind != t_ptr && !isempty (a.t))
                p = placeof (keep (a, x->pos));
        }

        if (p && placetype (p))
        {
            val_t v = overloaded ((op_t)x->op, p, x->b, want, x->pos);

            if (v.t)
                return v;
        }

        if (p)
            a = loadfrom (p, x->pos);

        if (!isquiet (x->b))
            a = hold (a, x->pos);

        b = expr (x->b, isshift && !isopen (x->b) ? 0 : baseof (a.t));
    }

    return binary ((op_t)x->op, a, b, x->pos);
}

/* Return the negative of A, or its opposite.  */
val_t
negate (node_t n, type_t want)
{
    const tree_t *x = N (n), *y = N (x->a);

    /* The smallest number has no positive one.  */
    if (x->op == o_neg && y->kind == n_int)
    {
        type_t t = y->b ? typeby (y->b) : want ? baseof (want) : 0;

        if (!t || T (t)->kind != t_int)
            t = typeopen ();

        if (T (t)->isopen)
            return opennumber (t, -ints.at[y->a], x->pos);

        if (!T (t)->issigned || ints.at[y->a] > (uwide_t)typemax (t) + 1)
            fail (x->pos, "this number is not a `%s`", typetext (t));

        return number (t, -ints.at[y->a]);
    }

    if (x->op == o_not && T (baseof (want))->kind != t_int && y->kind == n_bin
        && (y->op == o_both || y->op == o_either))
        return logic (n);

    val_t a = expr (x->a, want);

    if (a.t == ty_never)
        return a;

    if (T (baseof (a.t))->kind > t_float)
    {
        val_t v = overloaded ((op_t)x->op, placeof (keep (a, x->pos)), 0, want,
                              x->pos);

        if (v.t)
            return v;
    }

    a = coerce (a, baseof (a.t), x->pos);

    if (x->op == o_neg)
        a.t = fixed (a.t);

    const typeinfo_t *t = T (a.t);

    if (x->op == o_not
            ? t->kind != t_int && t->kind != t_bool
            : t->kind != t_float && (t->kind != t_int || !t->issigned))
        fail (x->pos, "`%s` has no operator `%s`", typetext (a.t),
              x->op == o_not ? "!" : "-");

    uint32_t l = temp (a.t, x->pos), dst = placeof (l);
    stmt_t *s = put (s_un, x->pos);

    s->op = x->op;
    s->dst = dst;
    s->a = a.o;

    if (x->op == o_neg && t->kind == t_int && g->mode != 2)
    {
        s->check = x_open;
        s->why = y_over;
    }

    return (val_t){ opnd (v_copy, placeof (l)), a.t };
}

/* Return the value of N as another type.  */
val_t
cast (node_t n)
{
    const tree_t *x = N (n);
    type_t t = resolve (x->b, &g->env);
    type_t want = isopen (x->a) ? t : 0;
    const typeinfo_t *p = T (baseof (t));

    /* A pointer tells what a number behind a reference is.  */
    if (N (x->a)->kind == n_ref && p->kind == t_ptr && T (p->of)->kind == t_int)
        want = typeref (p->of, N (x->a)->op);

    val_t v = expr (x->a, want);

    if (v.t == t || v.t == ty_never)
        return coerce (v, t, x->pos);

    type_t base = baseof (t);

    if (T (v.t)->kind == t_refine)
        v = coerce (v, baseof (v.t), x->pos);

    if (v.t != base)
    {
        const typeinfo_t *a = T (v.t), *b = T (base);
        bool isnum = a->kind == t_int || a->kind == t_float;
        bool isthin = a->kind == t_ptr && !isfat (v.t);
        bool good = false;

        if (b->kind == t_int)
            good = isnum || a->kind == t_bool || (isthin && base == ty_usize);
        else if (b->kind == t_float)
            good = isnum;
        else if (b->kind == t_ptr && !isfat (base))
        {
            type_t of = a->of;

            if (a->kind == t_ref && T (of)->kind >= t_array
                && T (of)->kind <= t_slice)
                of = T (of)->of;
            else if (a->kind == t_ref && T (of)->kind == t_str)
                of = ty_u8;

            good = isthin || v.t == ty_usize
                   || (a->kind == t_ref && (a->ismut || !b->ismut)
                       && (of == b->of || a->of == b->of));
        }

        if (a->kind == t_enum && b->kind == t_int)
        {
            each (y, layout (v.t)->fields)
                if (countof (T (y)->args))
                    fail (x->pos, "a variant of `%s` has values",
                          typetext (v.t));

            uint32_t from = placeof (keep (v, x->pos));
            uint32_t l = temp (tagof (v.t), x->pos), dst = placeof (l);
            stmt_t *s = put (s_tag, x->pos);

            s->dst = dst;
            s->place = from;
            v = (val_t){ opnd (v_copy, placeof (l)), tagof (v.t) };
            good = true;
        }

        if (!good)
            fail (x->pos, "a `%s` cannot become a `%s`", typetext (v.t),
                  typetext (t));

        if (v.t != base)
        {
            uint32_t l = temp (base, x->pos), dst = placeof (l);
            stmt_t *s = put (s_cast, x->pos);

            s->dst = dst;
            s->a = v.o;
            v = (val_t){ opnd (v_copy, placeof (l)), base };
        }
    }

    return coerce (v, t, x->pos);
}
