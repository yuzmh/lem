/* gen.c - Checks the types of a function and makes its MIR, in one walk.

   Part of the LEM project, under the MIT License.
   SPDX-License-Identifier: MIT

   Types flow down as what is wanted, and up as what is there.  The type of each
   name is known where it is declared, so there is nothing to solve later.
   Functions with <> are checked for each set of types that they are used with.

   Everything that could go wrong at run time becomes a check here, and prove.c
   removes those that cannot fail.  */

#define _GNU_SOURCE
#include "gen.h"
#include <stdlib.h>
#include <string.h>

struct gen *g;

__typeof__ (insts) insts;
__typeof__ (blobs) blobs;

#define M (g->m)
#define pos_(n) (N (n)->pos)

/* Statements and places.  */

stmt_t *
put (uint8_t kind, uint32_t pos)
{
    block_t *b = M->blocks.at + g->cur;

    push (&b->stmts, (stmt_t){ .kind = kind, .pos = g->at ? g->at : pos });

    return b->stmts.at + b->stmts.n - 1;
}

uint32_t
temp (type_t t, uint32_t pos)
{
    uint32_t l = addlocal (M, t, 0, pos);

    push (&g->owned, l);

    return l;
}

uint32_t
placeof (uint32_t local)
{
    return addplace (M, local);
}

uint32_t
stepto (uint32_t place, uint32_t kind, uint32_t a, type_t t)
{
    return addstep (M, place, kind, a, t);
}

uint32_t
again (uint32_t place)
{
    place_t p = M->places.at[place];

    push (&M->places, p);

    return M->places.n - 1;
}

type_t
placetype (uint32_t place)
{
    return real (M->places.at[place].type);
}

bool
istemp (uint32_t place)
{
    const place_t *p = M->places.at + place;

    return !p->n && p->local && !M->locals.at[p->local].name
           && !M->locals.at[p->local].isparam;
}

/* Return whether T has no bytes that a statement would have to move.  */
static bool
isempty (type_t t)
{
    return t == ty_unit || t == ty_never;
}

val_t
number (type_t t, uwide_t bits)
{
    /* A number without a type is checked when it has one.  */
    return (val_t){
        addbits (M, t, T (real (t))->isopen ? bits : wrap (baseof (t), bits)), t
    };
}

/* Return a number at POS whose type is not known yet.  */
static val_t
opennumber (type_t t, uwide_t bits, uint32_t pos)
{
    return (val_t){
        addconst (M, (constant_t){ .type = t, .bits = bits, .a = pos }), t
    };
}

/* Return PLACE behind the reference that it has.  */
static uint32_t
deref (uint32_t place)
{
    return stepto (place, p_deref, 0, T (baseof (placetype (place)))->of);
}

val_t
refto (uint32_t place, bool ismut, uint32_t pos)
{
    type_t t = typeref (placetype (place), ismut);
    const place_t *p = M->places.at + place;
    bool isbehind = false;

    for (uint32_t i = 0; i < p->n; i++)
        isbehind |= M->projs.at[p->first + i].kind == p_deref;

    if (!isbehind)
        M->locals.at[p->local].isborrowed = true;

    uint32_t to = temp (t, pos), dst = placeof (to);
    stmt_t *s = put (s_ref, pos);

    s->op = ismut;
    s->dst = dst;
    s->place = place;

    return (val_t){ opnd (v_move, placeof (to)), t };
}

val_t
loadfrom (uint32_t place, uint32_t pos)
{
    type_t t = placetype (place), base = baseof (t);

    if (!t)
        fail (pos, "`%s` has no value here",
              textof (M->locals.at[M->places.at[place].local].name));

    if (isempty (t))
        return (val_t){ 0, t };

    if (T (base)->kind == t_slice || T (base)->kind == t_str)
        fail (pos, "a value of `%s` has no known size; use a reference",
              typetext (t));

    if (layout (t)->iscopy)
        return (val_t){ opnd (v_copy, place), t };

    if (istemp (place))
        return (val_t){ opnd (v_move, place), t };

    /* A copy of a &mut borrows from the first one.  */
    if (T (base)->kind == t_ref)
    {
        uint32_t to = deref (again (place));

        needsmut (to, pos);
        guard (to, true, pos);

        return refto (to, true, pos);
    }

    const place_t *p = M->places.at + place;

    if (p->n && !M->locals.at[p->local].isapart)
        fail (pos,
              "a `%s` cannot be moved out of what contains it; take it "
              "apart with a pattern, or borrow it",
              typetext (t));

    return (val_t){ opnd (v_move, place), t };
}

void
storeto (uint32_t place, val_t v, uint32_t pos)
{
    if (isempty (v.t) || !v.o)
        return;

    stmt_t *s = put (s_use, pos);

    s->dst = place;
    s->a = v.o;
}

uint32_t
keep (val_t v, uint32_t pos)
{
    if (kindof (v.o) == v_move && istemp (indexof (v.o)))
        return M->places.at[indexof (v.o)].local;

    uint32_t l = temp (v.t, pos);

    storeto (placeof (l), v, pos);

    return l;
}

/* Return V so that nothing that runs later changes it.  */
static val_t
hold (val_t v, uint32_t pos)
{
    if (kindof (v.o) != v_copy && kindof (v.o) != v_move)
        return v;

    if (istemp (indexof (v.o)))
        return v;

    uint32_t l = keep (v, pos);

    return (val_t){ opnd (layout (v.t)->iscopy ? v_copy : v_move, placeof (l)),
                    v.t };
}

/* Return whether N only reads, so that its order does not matter.  */
static bool
isquiet (node_t n)
{
    const tree_t *x = N (n);

    switch (x->kind)
    {
    case n_int:
    case n_float:
    case n_text:
    case n_bool:
    case n_name:
        return true;
    case n_field:
    case n_ref:
    case n_deref:
    case n_un:
    case n_cast:
        return isquiet (x->a);
    case n_bin:
    case n_index:
        return isquiet (x->a) && isquiet (x->b);
    }

    return false;
}

/* Return whether N is a number without a type.  */
static bool
isopen (node_t n)
{
    const tree_t *x = N (n);

    if (x->kind == n_un && x->op == o_neg)
        return isopen (x->a);

    return (x->kind == n_int || x->kind == n_float) && !x->b;
}

/* Blocks and scopes.  */

void
jump (uint32_t to)
{
    block_t *b = M->blocks.at + g->cur;

    b->end = e_goto;
    b->to[0] = to;
}

void
branch (val_t v, uint32_t yes, uint32_t no)
{
    block_t *b = M->blocks.at + g->cur;

    b->end = e_if;
    b->cond = v.o;
    b->to[0] = yes;
    b->to[1] = no;

    /* After a value that never comes there is no branch.  */
    if (!v.o)
        b->end = e_stop;
}

/* Go on in a block that nothing reaches.  */
static void
stop (uint8_t end)
{
    M->blocks.at[g->cur].end = end;
    g->cur = addblock (M);
}

void
enter (void)
{
    push (&g->scopes, g->owned.n);
    push (&g->scopes, g->vars.n);
}

void
leavescopes (uint32_t depth, uint32_t pos)
{
    for (uint32_t i = g->owned.n; i-- > g->scopes.at[depth];)
    {
        uint32_t l = g->owned.at[i];
        const local_t *x = M->locals.at + l;
        bool isdrop = x->type && layout (x->type)->isdrop && !x->isapart;
        bool isborrowed = x->isborrowed;

        if (isdrop)
        {
            uint32_t p = placeof (l);

            put (s_drop, pos)->place = p;
        }

        if (isborrowed)
        {
            uint32_t p = placeof (l);

            put (s_dead, pos)->place = p;
        }
    }
}

void
quit (uint32_t pos)
{
    leavescopes (g->scopes.n - 2, pos);
    g->vars.n = g->scopes.at[--g->scopes.n];
    g->owned.n = g->scopes.at[--g->scopes.n];
}

/* End the scope at END, but keep V, which is at POS.  */
static val_t
quitwith (val_t v, uint32_t pos, uint32_t end)
{
    if (v.o && kindof (v.o) != v_const)
    {
        /* The result belongs to the scope outside.  */
        uint32_t l = addlocal (M, v.t, 0, pos);

        storeto (placeof (l), v, pos);
        quit (end);
        push (&g->owned, l);

        return loadfrom (placeof (l), pos);
    }

    quit (end);

    return v;
}

void
bindname (sym_t name, uint32_t mark, uint32_t local)
{
    push (&g->vars, (struct var){ name, mark, local });
}

/* Return the local for the name N, or 0.  */
static uint32_t
findname (node_t n)
{
    const tree_t *x = N (n);

    if (x->kind != n_name || x->c)
        return 0;

    for (uint32_t i = g->vars.n; i-- > g->hidden;)
        if (g->vars.at[i].name == x->a && g->vars.at[i].mark == x->extra)
            return g->vars.at[i].local;

    return 0;
}

/* Contracts.  */

/* Return whether the condition N can be an assumption: no part of it could be
   without a value.  */
static bool
isplain (node_t n)
{
    const tree_t *x = N (n);

    switch (x->kind)
    {
    case n_int:
    case n_bool:
    case n_name:
        return true;
    case n_field:
    case n_cast:
    case n_un:
    case n_deref:
        return isplain (x->a);
    case n_method:
        return !strcmp (textof (x->b), "len") && !countof (x->c)
               && isplain (x->a);
    case n_bin:
        return x->op != o_div && x->op != o_rem && x->op != o_shl
               && x->op != o_shr && x->op != o_either && x->op != o_both
               && isplain (x->a) && isplain (x->b);
    }

    return false;
}

/* Check the condition N, or assume it if this is mode 2.  */
static void
require (node_t n)
{
    const tree_t *x = N (n);

    if (x->kind == n_bin && x->op == o_both)
    {
        require (x->a);
        require (x->b);

        return;
    }

    if (g->mode == 2 && !isplain (n))
        return;

    val_t v = exprto (n, ty_bool);
    stmt_t *s = put (g->mode == 2 ? s_assume : s_check, x->pos);

    s->a = v.o;
    s->why = g->why;
    s->check = g->mode == 2 ? x_never : x_open;
}

/* What `inside` changes.  */
struct outside
{
    env_t env;
    uint32_t granted, hidden, nvars, at;
    uint8_t mode, why;
};

/* Let names mean what they do in E, until `back`.  Errors are those of POS, as
   whoever has to keep a condition is there.  */
static struct outside
inside (env_t e, uint8_t mode, uint8_t why, uint32_t pos)
{
    struct outside o
        = { g->env, g->granted, g->hidden, g->vars.n, g->at, g->mode, g->why };

    if (!g->at)
        g->at = pos;

    g->env = e;
    g->granted = 0;
    g->hidden = g->vars.n;
    g->mode = mode;
    g->why = why;

    return o;
}

static void
back (struct outside o)
{
    g->env = o.env;
    g->granted = o.granted;
    g->hidden = o.hidden;
    g->vars.n = o.nvars;
    g->at = o.at;
    g->mode = o.mode;
    g->why = o.why;
}

/* Check or assume all conditions of the attribute NAME.  */
static void
requireall (list_t attrs, const char *name)
{
    each (a, attrs) if (!strcmp (textof (N (a)->a), name)) each (x, N (a)->b)
        require (x);
}

/* Check or assume that LOCAL fits the refinement T.  */
static void
refined (type_t t, uint32_t local, uint8_t mode, uint32_t pos)
{
    decl_t d = T (t)->decl;
    env_t e = { D (d)->mod, 0, D (d)->generics, T (t)->args, D (d)->feats };
    struct outside o = inside (e, mode, y_refine, pos);

    bindname (symof ("self"), 0, local);
    require (N (D (d)->node)->d);
    back (o);
}

/* Return whether T is a struct with an invariant.  */
static bool
hasinv (type_t t)
{
    return T (t)->kind == t_struct && attrof (D (T (t)->decl)->attrs, "inv");
}

/* Check or assume the invariant of the struct in PLACE.  */
static void
invariant (uint32_t place, uint8_t mode, uint32_t pos)
{
    type_t t = placetype (place);
    decl_t d = T (t)->decl;
    env_t e = { D (d)->mod, t, D (d)->generics, T (t)->args, D (d)->feats };

    if (g->mode)
        return;

    val_t r = refto (place, false, pos);
    uint32_t l = keep (r, pos);
    struct outside o = inside (e, mode, y_inv, pos);

    bindname (symof ("self"), 0, l);
    requireall (D (d)->attrs, "inv");
    back (o);
}

/* Return whether the tree N reads the field NAME of self.  */
static bool
mentions (node_t n, sym_t name)
{
    const tree_t *x = N (n);

    switch (x->kind)
    {
    case n_field:
        return x->b == name || mentions (x->a, name);
    case n_bin:
    case n_index:
        return mentions (x->a, name) || mentions (x->b, name);
    case n_un:
    case n_cast:
    case n_deref:
    case n_method:
        return mentions (x->a, name);
    case n_int:
    case n_bool:
    case n_name:
        return false;
    }

    return true;
}

/* For each struct with an invariant around PLACE whose invariant reads this
   field: check it, or fail if PLACE is to be borrowed.  */
void
guard (uint32_t place, bool isborrow, uint32_t pos)
{
    place_t p = M->places.at[place];
    type_t t = M->locals.at[p.local].type;

    for (uint32_t i = 0; i < p.n; i++)
    {
        proj_t x = M->projs.at[p.first + i];
        type_t base = baseof (t);

        if (x.kind == p_field && hasinv (base))
        {
            decl_t d = T (base)->decl;
            sym_t name = N (itemof (N (D (d)->node)->c, x.a))->a;
            bool isread = false;

            each (a, D (d)->attrs) if (!strcmp (textof (N (a)->a), "inv"))
                each (y, N (a)->b) isread |= mentions (y, name);

            if (isread && isborrow)
                fail (pos,
                      "`%s` is part of an invariant, so nobody can borrow "
                      "it with &mut",
                      textof (name));

            if (isread)
            {
                push (&M->places, (place_t){ p.local, base, p.first, i });
                invariant (M->places.n - 1, 1, pos);
            }
        }

        /* The type behind this step.  */
        switch (x.kind)
        {
        case p_deref:
        case p_index:
            t = T (base)->of;
            break;
        case p_field:
            t = itemof (T (base)->kind == t_range   ? layout (base)->fields
                        : T (base)->kind == t_tuple ? T (base)->args
                                                    : layout (base)->fields,
                        x.a);
            break;
        case p_variant:
            t = itemof (layout (base)->fields, x.a);
            break;
        }
    }
}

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
    }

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
static val_t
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

/* End the program unless V holds.  */
static void
ensurethat (val_t v, uint8_t why, uint32_t pos)
{
    stmt_t *s = put (s_check, pos);

    s->a = v.o;
    s->why = why;
    s->check = g->mode == 2 ? x_never : x_open;
}

val_t
binary (op_t op, val_t a, val_t b, uint32_t pos)
{
    static const char *const signs[]
        = { "+",  "-", "*",  "/", "%",  "&",  "|",  "^",  "<<", ">>", "==",
            "!=", "<", "<=", ">", ">=", "+%", "-%", "*%", "&&", "||" };
    bool iscompare = op >= o_eq && op <= o_ge;
    bool isshift = op == o_shl || op == o_shr;

    if (a.t == ty_never || b.t == ty_never)
        return (val_t){ 0, iscompare ? ty_bool : ty_never };

    a = coerce (a, baseof (a.t), pos);
    b = coerce (b, baseof (b.t), pos);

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
        each (x, layout (a.t)->fields) isenum &= !countof (T (x)->args);

    bool good = iscompare ? isint || isfloat || isenum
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

    if (isshift)
    {
        val_t bits = number (b.t, t->bits);

        ensurethat (operate (o_lt, b, bits, ty_bool, pos), y_shift, pos);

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
        ensurethat (operate (o_ne, b, number (b.t, 0), ty_bool, pos), y_zero,
                    pos);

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

/* Return the value of the operator N.  */
static val_t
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

        a = expr (x->a, want);

        if (!isquiet (x->b))
            a = hold (a, x->pos);

        b = expr (x->b, isshift && !isopen (x->b) ? 0 : baseof (a.t));
    }

    return binary ((op_t)x->op, a, b, x->pos);
}

/* Return the negative of A, or its opposite.  */
static val_t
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
static val_t
cast (node_t n)
{
    const tree_t *x = N (n);
    type_t t = resolve (x->b, &g->env);
    val_t v = expr (x->a, isopen (x->a) ? t : 0);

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
            each (y, layout (v.t)->fields) if (countof (T (y)->args))
                fail (x->pos, "a variant of `%s` has values", typetext (v.t));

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

/* Places.  */

/* Return PLACE behind all its references.  */
static uint32_t
derefall (uint32_t place)
{
    while (T (baseof (placetype (place)))->kind == t_ref)
        place = deref (place);

    return place;
}

/* Return the length of the array or the slice in PLACE.  */
static val_t
lengthof (uint32_t place, uint32_t pos)
{
    const typeinfo_t *t = T (baseof (placetype (place)));

    if (t->kind == t_array)
        return number (ty_usize, t->value);

    /* A slice always is behind a reference or a pointer.  */
    place_t p = M->places.at[place];
    uint32_t ref = again (place);

    M->places.at[ref].n = p.n - 1;
    M->places.at[ref].type = typeref (p.type, false);

    uint32_t l = temp (ty_usize, pos), dst = placeof (l);
    stmt_t *s = put (s_len, pos);

    s->dst = dst;
    s->a = opnd (v_copy, ref);

    return (val_t){ opnd (v_copy, placeof (l)), ty_usize };
}

/* Return whether PLACE can change.  */
static bool
ismutable (uint32_t place)
{
    place_t p = M->places.at[place];
    type_t t = M->locals.at[p.local].type;
    bool ismut = M->locals.at[p.local].ismut || istemp (placeof (p.local));
    bool isonly = true;

    for (uint32_t i = 0; i < p.n; i++)
    {
        proj_t x = M->projs.at[p.first + i];
        const typeinfo_t *y = T (baseof (t));

        switch (x.kind)
        {
        case p_deref:
            isonly = y->ismut && (isonly || y->kind == t_ptr);
            ismut = isonly;
            t = y->of;
            break;
        case p_index:
            t = y->of;
            break;
        default:
            t = itemof (y->kind == t_tuple ? y->args
                                           : layout (baseof (t))->fields,
                        x.a);
        }
    }

    return ismut;
}

/* Fail unless PLACE can change.  */
void
needsmut (uint32_t place, uint32_t pos)
{
    if (ismutable (place))
        return;

    const place_t *p = M->places.at + place;
    sym_t name = M->locals.at[p->local].name;

    fail (pos, "this cannot change, because `%s` is not %s",
          name ? textof (name) : "it", p->n ? "mutable" : "`mut`");
}

/* Return the element of PLACE at the index N.  */
static uint32_t
element (uint32_t place, node_t n, uint32_t pos)
{
    place = derefall (place);

    const typeinfo_t *t = T (baseof (placetype (place)));

    if (t->kind != t_array && t->kind != t_slice)
        fail (pos, "`%s` has no elements", typetext (placetype (place)));

    type_t of = t->of;

    if (N (n)->kind == n_range)
    {
        /* A part of it, which is another slice.  */
        needs (g->env.feats, bit (i_range), N (n)->pos);

        if (N (n)->op)
            fail (N (n)->pos, "a slice ends before its last index; use `..`");

        val_t low = exprto (N (n)->a, ty_usize);

        low = hold (low, pos);

        val_t high = hold (exprto (N (n)->b, ty_usize), pos);
        val_t len = lengthof (place, pos);
        bool ismut = ismutable (place);

        ensurethat (operate (o_le, low, high, ty_bool, pos), y_bound, pos);
        ensurethat (operate (o_le, high, len, ty_bool, pos), y_bound, pos);

        val_t all = coerce (refto (place, ismut, pos),
                            typeref (typeslice (of), ismut), pos);
        uint32_t l = temp (all.t, pos), dst = placeof (l);
        uint32_t list = M->lists.n;

        push (&M->lists, 1);
        push (&M->lists, high.o);

        stmt_t *s = put (s_offset, pos);

        s->dst = dst;
        s->a = all.o;
        s->b = low.o;
        s->list = list;

        return deref (placeof (l));
    }

    val_t i = exprto (n, ty_usize);
    uint32_t l = keep (hold (i, pos), pos);
    val_t len = lengthof (place, pos);
    uint32_t at = placeof (l);
    stmt_t *s = put (s_bound, pos);

    s->a = opnd (v_copy, at);
    s->b = len.o;
    s->why = y_bound;
    s->check = g->mode == 2 ? x_never : x_open;

    return stepto (place, p_index, l, of);
}

/* Return the field NAME of PLACE.  */
static uint32_t
fieldof (uint32_t place, sym_t name, uint32_t pos)
{
    place = derefall (place);

    type_t t = baseof (placetype (place));
    const typeinfo_t *x = T (t);
    int i = -1;

    if (x->kind == t_struct)
    {
        i = memberof (x->decl, name);

        if (i >= 0)
        {
            node_t m = itemof (N (D (x->decl)->node)->c, i);

            if (!N (m)->op && !g->mode && !sees (g->env.mod, D (x->decl)->mod))
                fail (pos, "the field `%s` of `%s` is private", textof (name),
                      typetext (t));

            return stepto (place, p_field, i, itemof (layout (t)->fields, i));
        }
    }
    else if (x->kind == t_tuple)
    {
        i = strspn (textof (name), "0123456789") == lenof (name)
                ? atoi (textof (name))
                : -1;

        if (i >= 0 && i < (int)countof (x->args))
            return stepto (place, p_field, i, itemof (x->args, i));
    }
    else if (x->kind == t_range)
    {
        i = !strcmp (textof (name), "start") ? 0
            : !strcmp (textof (name), "end") ? 1
                                             : -1;

        if (i >= 0)
            return stepto (place, p_field, i, x->of);
    }

    fail (pos, "`%s` has no field `%s`", typetext (t), textof (name));
}

/* Allow the unsafe capabilities SET here, if the attributes grant them.  */
static void
needscap (uint32_t set, const char *what, uint32_t pos)
{
    uint32_t left = set & ~g->granted;

    if (left)
        fail (pos, "%s needs `#[unsafe(%s)]`", what,
              featnames[__builtin_ctz (left)]);
}

static val_t with (node_t n, type_t want, uint32_t *isplace);

uint32_t
place (node_t n)
{
    const tree_t *x = N (n);

    switch (x->kind)
    {
    case n_name:
    {
        uint32_t l = findname (n);

        if (l)
            return placeof (l);

        sym_t rest;
        decl_t d = x->c ? 0 : pathof (n, &g->env, &rest, NULL);

        if (d && D (d)->kind == n_static)
        {
            val_t v = expr (n, 0);

            return deref (placeof (keep (v, x->pos)));
        }

        break;
    }

    case n_field:
        return fieldof (place (x->a), x->b, x->pos);

    case n_index:
        return element (place (x->a), x->b, x->pos);

    case n_with:
    {
        uint32_t p = 0;
        val_t v = with (n, 0, &p);

        return p ? p : placeof (keep (v, x->pos));
    }

    case n_deref:
    {
        uint32_t p = place (x->a);
        uint8_t kind = T (baseof (placetype (p)))->kind;

        if (kind == t_ptr)
            needscap (bit (i_mem), "reading through a pointer", x->pos);
        else if (kind != t_ref)
            fail (x->pos, "`%s` is not a reference", typetext (placetype (p)));

        return deref (p);
    }
    }

    return placeof (keep (expr (n, 0), x->pos));
}

/* Calls.  */

/* Set the names in <> of D that the type T for the tree N tells.  ARGS has
   those that are known.  */
static void
infer (node_t n, type_t t, decl_t d, uint32_t *args)
{
    const tree_t *x = N (n);
    const typeinfo_t *y = T (t);

    if (!t || t == ty_never)
        return;

    switch (x->kind)
    {
    case n_name:
        /* Self has the names of the impl.  */
        if (!x->c && !strcmp (textof (x->a), "Self") && D (d)->impl)
            infer (N (D (d)->impl)->a, t, d, args);

        if (!x->c)
            each (p, D (d)->generics) if (N (p)->a == x->a)
            {
                if (!args[i_p])
                    args[i_p] = fixed (t);

                return;
            }

        if (countof (x->b) && countof (x->b) == countof (y->args))
            each (a, x->b) infer (a, itemof (y->args, i_a), d, args);
        else if (countof (x->b) == 1 && y->kind == t_range)
            infer (itemof (x->b, 0), y->of, d, args);

        break;

    case n_ref:
    case n_ptr:
        if (y->kind == (x->kind == n_ref ? t_ref : t_ptr))
            infer (x->a, y->of, d, args);
        break;

    case n_slice:
        if (y->kind == t_slice || y->kind == t_array)
            infer (x->a, y->of, d, args);
        break;

    case n_repeat:
        if (y->kind == t_array)
        {
            infer (x->a, y->of, d, args);

            if (N (x->b)->kind == n_name)
                infer (x->b, typevalue (y->value, ty_usize), d, args);
        }
        break;

    case n_tuple:
        if (y->kind == t_tuple && countof (y->args) == countof (x->a))
            each (a, x->a) infer (a, itemof (y->args, i_a), d, args);
        break;
    }
}

/* Return whether the tree N has a name in <> of D that ARGS does not know.  */
static bool
isunknown (node_t n, decl_t d, const uint32_t *args)
{
    const tree_t *x = N (n);

    if (!n)
        return false;

    switch (x->kind)
    {
    case n_name:
        if (!x->c)
            each (p, D (d)->generics) if (N (p)->a == x->a) return !args[i_p];

        each (a, x->b) if (isunknown (a, d, args)) return true;

        return false;

    case n_repeat:
        return isunknown (x->a, d, args) || isunknown (x->b, d, args);

    case n_ref:
    case n_ptr:
    case n_slice:
        return isunknown (x->a, d, args);

    case n_tuple:
        each (a, x->a) if (isunknown (a, d, args)) return true;
    }

    return false;
}

/* Values for parameters, or for the parts of a struct or a variant.  */
struct fit
{
    decl_t d; /* Whose names in <> are looked for.  */
    type_t self;
    uint32_t args[32];
};

/* Return the type of the tree N, or 0 if F does not know enough.  */
static type_t
typeof_ (node_t n, struct fit *f)
{
    if (isunknown (n, f->d, f->args))
        return 0;

    env_t e
        = envof (f->d, f->self, listof (f->args, countof (D (f->d)->generics)));

    return resolve (n, &e);
}

/* Set the arguments in <> that the program wrote.  */
static void
explicit (struct fit *f, list_t from, uint32_t first, uint32_t pos)
{
    uint32_t count = countof (D (f->d)->generics);

    if (!countof (from))
        return;

    if (countof (from) != count - first)
        fail (pos, "there are %u parameters in <>, and not %u", count - first,
              countof (from));

    each (a, from)
    {
        node_t p = itemof (D (f->d)->generics, first + i_a);

        if (N (p)->c)
        {
            env_t e = envof (f->d, f->self, 0);
            type_t of = resolve (N (p)->c, &e);

            if (N (a)->kind == n_name)
            {
                type_t t = resolve (a, &g->env);

                if (T (t)->kind == t_value)
                {
                    f->args[first + i_a] = t;
                    continue;
                }
            }

            f->args[first + i_a] = typevalue (numberof (a, of, &g->env), of);
        }
        else
            f->args[first + i_a] = resolve (a, &g->env);
    }
}

/* Return the list of the arguments in <>, or fail if one is unknown.  */
static list_t
allknown (struct fit *f, uint32_t pos)
{
    uint32_t count = countof (D (f->d)->generics);

    for (uint32_t i = 0; i < count; i++)
        if (!f->args[i])
            fail (pos, "nothing tells what `%s` is; write it as `%s::<...>`",
                  textof (N (itemof (D (f->d)->generics, i))->a),
                  textof (D (f->d)->name));

    list_t l = listof (f->args, count);

    if (count)
        checkargs (f->d, l, pos);

    return l;
}

/* Compute COUNT values for the trees of types TYPES, and write them to TO.
   Numbers without a type wait for the others.  */
static void
fitall (struct fit *f, const node_t *types_, const node_t *values,
        uint32_t count, val_t *to)
{
    for (int late = 0; late < 2; late++)
        for (uint32_t i = 0; i < count; i++)
        {
            type_t t = late && to[i].t ? 0 : typeof_ (types_[i], f);

            if (late ? to[i].t != 0 : !t && isopen (values[i]))
                continue;

            to[i] = expr (values[i], t);

            if (!t)
                infer (types_[i], to[i].t, f->d, f->args);

            t = typeof_ (types_[i], f);

            if (!t)
                fail (pos_ (values[i]), "the type of this is not clear");

            to[i] = coerce (to[i], t, pos_ (values[i]));

            for (uint32_t k = i + 1; k < count; k++)
                if (!isquiet (values[k]))
                {
                    to[i] = hold (to[i], pos_ (values[i]));
                    break;
                }
        }
}

/* Return a new T of the parts V.  VARIANT is that of an enum.  */
static val_t
make (type_t t, uint32_t variant, const val_t *v, uint32_t count, uint32_t pos)
{
    uint32_t l = temp (t, pos), dst = placeof (l), list = M->lists.n;

    push (&M->lists, count);

    for (uint32_t i = 0; i < count; i++)
        push (&M->lists, v[i].o);

    stmt_t *s = put (s_make, pos);

    s->op = variant;
    s->dst = dst;
    s->list = list;

    if (hasinv (t))
        invariant (placeof (l), 1, pos);

    return loadfrom (placeof (l), pos);
}

/* Return variant I of the enum D, or the struct D, with the values in LIST.
   They are in order, or have names.  */
static val_t
construct (decl_t d, int i, list_t list, bool isnamed, list_t explicit_,
           type_t want, uint32_t pos)
{
    const tree_t *x = N (D (d)->node);
    list_t parts = i < 0 ? x->c : N (itemof (x->c, i))->b;
    uint32_t count = countof (parts);
    struct fit f = { .d = d };
    node_t trees[count + 1], values[count + 1];
    val_t v[count + 1];
    uint32_t order[count + 1];

    if (i > 255)
        fail (pos, "an enum with values has at most 256 variants");

    memset (v, 0, sizeof v);

    if (countof (list) != count)
        fail (pos, "there are %u values, and not %u", count, countof (list));

    if (count
        && isnamed
               != (i < 0 ? strcmp (textof (N (itemof (parts, 0))->a), "0") != 0
                         : N (itemof (x->c, i))->op))
        fail (pos, isnamed ? "these values have no names"
                           : "these values need names, as in `name: value`");

    explicit (&f, explicit_, 0, pos);

    if (want && T (baseof (want))->decl == d)
        for (uint32_t k = 0; k < countof (T (baseof (want))->args); k++)
            if (!f.args[k])
                f.args[k] = itemof (T (baseof (want))->args, k);

    for (uint32_t k = 0; k < count; k++)
    {
        node_t n = itemof (list, k);

        order[k] = k;

        if (isnamed)
        {
            uint32_t to = 0;

            while (to < count && N (itemof (parts, to))->a != N (n)->a)
                to++;

            if (to == count)
                fail (pos_ (n), "there is no field `%s`", textof (N (n)->a));

            for (uint32_t j = 0; j < k; j++)
                if (order[j] == to)
                    fail (pos_ (n), "the field `%s` is here twice",
                          textof (N (n)->a));

            order[k] = to;
            n = N (n)->b;
        }

        const tree_t *m = N (itemof (parts, order[k]));

        if (i < 0 && !m->op && !sees (g->env.mod, D (d)->mod))
            fail (pos_ (n), "the field `%s` is private", textof (m->a));

        values[k] = n;
        trees[k] = m->b;
    }

    fitall (&f, trees, values, count, v);

    val_t sorted[count + 1];

    for (uint32_t k = 0; k < count; k++)
        sorted[order[k]] = v[k];

    type_t t = typenamed (i < 0 ? t_struct : t_enum, d, allknown (&f, pos));

    needs (g->env.feats, layout (t)->feats, pos);

    return make (t, i < 0 ? 0 : i, sorted, count, pos);
}

/* Bind the parameters of D to LOCALS.  */
static void
bindparams (decl_t d, const uint32_t *locals)
{
    each (p, N (D (d)->node)->c) bindname (N (p)->a, 0, locals[i_p]);
}

/* Call function I with the values V.  */
static val_t
callinst (inst_t i, val_t *v, uint32_t count, uint32_t pos)
{
    decl_t d = F (i)->decl;
    list_t attrs = D (d)->attrs;
    bool haspre = attrof (attrs, "pre"), haspost = attrof (attrs, "post");
    uint32_t locals[count + 1];
    node_t cap = attrof (attrs, "unsafe");
    uint32_t caps
        = (cap ? featset (cap) : 0) | (D (d)->isextern ? bit (i_ffi) : 0);

    if (caps)
        needscap (caps, print ("calling `%s`", textof (D (d)->name)), pos);

    if (g->mode && !N (D (d)->node)->isconst && !attrof (attrs, "pure"))
        fail (pos, "a condition only calls functions that are `const` or "
                   "`#[pure]`");

    /* The caller has to make sure of what the function asks for.  */
    if (haspre || haspost)
    {
        for (uint32_t k = 0; k < count; k++)
        {
            locals[k] = keep (v[k], pos);
            v[k] = isempty (v[k].t)
                       ? v[k]
                       : (val_t){ opnd (layout (v[k].t)->iscopy ? v_copy
                                                                : v_move,
                                        placeof (locals[k])),
                                  v[k].t };
        }
    }

    env_t e = envof (d, F (i)->self, F (i)->args);

    if (haspre)
    {
        struct outside o = inside (e, 1, y_pre, pos);

        bindparams (d, locals);
        requireall (attrs, "pre");
        back (o);
    }

    uint32_t l = isempty (F (i)->result) ? 0 : temp (F (i)->result, pos);
    uint32_t dst = l ? placeof (l) : 0, list = M->lists.n;

    push (&M->lists, count);

    for (uint32_t k = 0; k < count; k++)
        push (&M->lists, v[k].o);

    stmt_t *s = put (s_call, pos);

    s->dst = dst;
    s->fn = i;
    s->list = list;

    if (F (i)->result == ty_never)
    {
        stop (e_stop);

        return (val_t){ 0, ty_never };
    }

    if (haspost && l)
    {
        struct outside o = inside (e, 2, y_post, pos);

        each (p, N (D (d)->node)->c) if (layout (v[i_p].t)->iscopy)
            bindname (N (p)->a, 0, locals[i_p]);

        bindname (symof ("result"), 0, l);

        /* What needs a value that the call took is not known.  */
        each (a, attrs) if (!strcmp (textof (N (a)->a), "post"))
            each (x, N (a)->b)
        {
            bool isknown = true;

            each (p, N (D (d)->node)->c) isknown &= layout (v[i_p].t)->iscopy;

            if (isknown)
                require (x);
        }

        back (o);
    }

    return l ? loadfrom (placeof (l), pos) : (val_t){ 0, F (i)->result };
}

/* Call D with the trees ARGS.  OBJECT is the place before the dot, or 0.  */
static val_t
call (decl_t d, type_t self, list_t explicit_, uint32_t object, list_t args,
      type_t want, uint32_t pos)
{
    const tree_t *x = N (D (d)->node);
    uint32_t count = countof (x->c), first = object != 0;
    struct fit f = { .d = d };
    node_t trees[count + 1], values[count + 1];
    val_t v[count + 1];

    memset (v, 0, sizeof v);

    if (countof (D (d)->generics) > 32)
        fail (pos, "there are more than 32 parameters in <>");

    if (countof (args) + first != count)
        fail (pos, "`%s` has %u parameters, and not %u", textof (D (d)->name),
              count - first, countof (args));

    if (!D (d)->ispub && !sees (g->env.mod, D (d)->mod))
        fail (pos, "`%s` is private", declpath (d));

    for (uint32_t i = 0; self && i < D (d)->nimpl; i++)
        f.args[i] = itemof (T (self)->args, i);

    f.self = self;

    if (countof (explicit_) == countof (D (d)->generics))
        explicit (&f, explicit_, 0, pos);
    else
        explicit (&f, explicit_, D (d)->nimpl, pos);

    if (itemof (x->d, 0))
        infer (itemof (x->d, 0), want, d, f.args);

    for (uint32_t i = first; i < count; i++)
    {
        trees[i] = N (itemof (x->c, i))->b;
        values[i] = itemof (args, i - first);
    }

    fitall (&f, trees + first, values + first, count - first, v + first);

    list_t list = allknown (&f, pos);

    if (!self && D (d)->impl)
        self = envof (d, 0, list).self;

    if (object)
    {
        /* The object is borrowed last, so its arguments can read it.  */
        env_t e = envof (d, self, list);
        type_t t = resolve (N (itemof (x->c, 0))->b, &e);

        if (T (t)->kind == t_ref && placetype (object) != t)
        {
            if (T (t)->ismut)
            {
                needsmut (object, pos);
                guard (object, true, pos);
            }

            v[0] = refto (object, T (t)->ismut, pos);
        }
        else
            v[0] = loadfrom (object, pos);

        v[0] = coerce (v[0], t, pos);
    }

    return callinst (instof (d, self, list), v, count, pos);
}

/* Return the value of a function that LEM has itself, or a value with type 0.
   These are what no function could do.  */
static val_t
native (sym_t name, node_t path, list_t args, uint32_t pos)
{
    const char *text = textof (name);
    list_t types_ = N (path)->b;
    bool isone = countof (types_) == 1;

    if (!strcmp (text, "size_of") || !strcmp (text, "align_of"))
    {
        if (!isone || countof (args))
            fail (pos, "write `%s::<T>()`", text);

        const typeinfo_t *t = layout (resolve (itemof (types_, 0), &g->env));

        return number (ty_usize, *text == 's' ? t->size : t->align);
    }

    if ((!strcmp (text, "slice_of") || !strcmp (text, "slice_mut"))
        && countof (args) == 2)
    {
        /* A slice from a pointer to its first element and its length.  */
        bool ismut = !strcmp (text, "slice_mut");
        val_t p = hold (expr (itemof (args, 0), 0), pos);
        val_t n = exprto (itemof (args, 1), ty_usize);

        needscap (bit (i_mem), "making a slice of a pointer", pos);

        if (T (p.t)->kind != t_ptr || isfat (p.t) || (ismut && !T (p.t)->ismut))
            fail (pos, "a pointer to the first element is expected");

        val_t v[] = { p, n };

        return make (typeref (typeslice (T (p.t)->of), ismut), 0, v, 2, pos);
    }

    return (val_t){ 0, 0 };
}

int
variantof (node_t n, type_t t)
{
    const tree_t *x = N (n);
    sym_t rest = x->a;

    t = baseof (t);

    if (T (t)->kind != t_enum)
        return -1;

    if (x->c)
    {
        decl_t d = pathof (n, &g->env, &rest, NULL);

        if (!strcmp (textof (N (x->c)->a), "Self") && !N (x->c)->c)
            d = T (baseof (g->env.self))->decl;

        if (d != T (t)->decl)
            fail (x->pos, "this is no variant of `%s`", typetext (t));
    }

    int i = memberof (T (t)->decl, rest);

    if (i < 0 && x->c)
        fail (x->pos, "`%s` has no variant `%s`", typetext (t), textof (rest));

    return i;
}

/* Return the value of the call N, or of a path without arguments.  LIST is
   what it gets, and ISNAMED tells whether these are fields.  */
static val_t
apply (node_t path, list_t list, bool iscall, bool isnamed, type_t want,
       uint32_t pos)
{
    const tree_t *x = N (path);
    sym_t rest = 0;
    node_t owner = 0;

    if (x->kind != n_name)
        fail (pos, "only functions can be called");

    if (!x->c && !strcmp (textof (x->a), "Self") && g->env.self)
    {
        /* Self has the arguments of the type.  */
        type_t t = baseof (g->env.self);

        if (T (t)->kind != t_struct)
            fail (pos, "Self is not a struct here");

        return construct (T (t)->decl, -1, list, isnamed, 0, t, pos);
    }

    decl_t d = pathof (path, &g->env, &rest, &owner);

    if (!d && !rest)
    {
        val_t v = iscall && !isnamed ? native (x->a, path, list, pos)
                                     : (val_t){ 0, 0 };

        if (v.t)
            return v;

        /* A variant needs no path where its enum is wanted.  */
        int i = want ? variantof (path, want) : -1;

        if (i >= 0)
            return construct (T (baseof (want))->decl, i, list, isnamed, 0,
                              want, pos);

        fail (x->pos, "there is no `%s` here", textof (x->a));
    }

    if (rest)
    {
        type_t t = 0;

        /* The type before it may leave its arguments out.  */
        if (d && D (d)->kind == n_enum && memberof (d, rest) >= 0)
            return construct (d, memberof (d, rest), list, isnamed,
                              N (owner)->b, want, pos);

        if (!d || !countof (D (d)->generics) || countof (N (owner)->b))
            t = resolve (owner, &g->env);

        if (t && T (baseof (t))->kind == t_enum
            && memberof (T (baseof (t))->decl, rest) >= 0)
            return construct (T (baseof (t))->decl,
                              memberof (T (baseof (t))->decl, rest), list,
                              isnamed, 0, baseof (t), pos);

        decl_t f = methodof (t ? t : typenamed (0, d, 0), rest);

        if (!f || !iscall || isnamed)
            fail (x->pos, "`%s` has no function `%s`",
                  t ? typetext (t) : declpath (d), textof (rest));

        if (dropof (t ? t : typenamed (0, d, 0)) == f)
            fail (pos, "values are dropped at the end of their scope");

        return call (f, t, x->b, 0, list, want, pos);
    }

    if (D (d)->kind == n_struct && (iscall || !countof (N (D (d)->node)->c)))
        return construct (d, -1, list, isnamed, x->b, want, pos);

    if (D (d)->kind != n_fn || !iscall || isnamed)
        fail (x->pos, "`%s` is not a value", declpath (d));

    if (N (D (d)->node)->ismacro)
        fail (x->pos, "a macro is called with `!`");

    return call (d, 0, x->b, 0, list, want, pos);
}

/* Return the value of `object.name (arguments)`.  */
static val_t
callmethod (node_t n, type_t want)
{
    const tree_t *x = N (n);
    uint32_t p = place (x->a);
    const char *text = textof (x->b);

    for (;;)
    {
        type_t t = fixed (placetype (p));
        decl_t d = methodof (t, x->b);

        if (!d && T (t)->kind == t_refine)
        {
            t = baseof (t);
            d = methodof (t, x->b);
        }

        if (d)
        {
            node_t params = N (D (d)->node)->c;

            if (!countof (params)
                || strcmp (textof (N (itemof (params, 0))->a), "self"))
                fail (x->pos, "`%s` has no parameter `self`", text);

            if (dropof (t) == d)
                fail (x->pos, "values are dropped at the end of their scope");

            return call (d, t, x->d, p, x->c, want, x->pos);
        }

        const typeinfo_t *y = T (t);

        /* What native types can do.  */
        if ((y->kind == t_slice || y->kind == t_array || y->kind == t_str)
            && !strcmp (text, "len") && !countof (x->c))
            return lengthof (p, x->pos);

        if (y->kind == t_ptr && !isfat (t))
        {
            uint32_t count = countof (x->c);

            if (!strcmp (text, "at") && count == 1)
            {
                val_t a = hold (loadfrom (p, x->pos), x->pos);
                val_t i = exprto (itemof (x->c, 0), ty_usize);
                uint32_t l = temp (t, x->pos), dst = placeof (l);
                stmt_t *s = put (s_offset, x->pos);

                s->dst = dst;
                s->a = a.o;
                s->b = i.o;

                return (val_t){ opnd (v_copy, placeof (l)), t };
            }

            if (!strcmp (text, "read") && !count)
            {
                needscap (bit (i_mem), "reading through a pointer", x->pos);

                uint32_t l = temp (y->of, x->pos);

                storeto (placeof (l),
                         (val_t){ opnd (v_copy, deref (p)), y->of }, x->pos);

                return loadfrom (placeof (l), x->pos);
            }

            if (!strcmp (text, "write") && count == 1 && y->ismut)
            {
                needscap (bit (i_mem), "writing through a pointer", x->pos);
                storeto (deref (p), exprto (itemof (x->c, 0), y->of), x->pos);

                return (val_t){ 0, ty_unit };
            }
        }

        if (y->kind != t_ref)
            fail (x->pos, "`%s` has no function `%s`", typetext (placetype (p)),
                  text);

        p = deref (p);
    }
}

/* Macros.  */

/* Remember the names that a quotation inserts.  */
static node_t
collectname (sym_t name, void *list)
{
    nums_t *l = list;

    for (uint32_t i = 0; i < l->n; i++)
        if (l->at[i] == name)
            return 0;

    push (l, name);

    return 0;
}

static val_t
quote (node_t n)
{
    const tree_t *x = N (n);
    nums_t found = { 0 }, ops = { 0 };

    if (!g->inst || !F (g->inst)->decl
        || !N (D (F (g->inst)->decl)->node)->ismacro)
        fail (x->pos, "only a macro can quote");

    copytree (x->a, 0, collectname, &found);

    for (uint32_t i = 0; i < found.n; i++)
    {
        node_t name = addnode (n_name, 0, x->pos, found.at[i], 0, 0, 0);

        push (&ops, exprto (name, ty_tree).o);
    }

    uint32_t l = temp (ty_tree, x->pos), dst = placeof (l);
    uint32_t list = M->lists.n;

    push (&M->lists, 1 + 2 * found.n);
    push (&M->lists, x->a);

    for (uint32_t i = 0; i < found.n; i++)
    {
        push (&M->lists, found.at[i]);
        push (&M->lists, ops.at[i]);
    }

    stmt_t *s = put (s_quote, x->pos);

    s->dst = dst;
    s->list = list;
    free (found.at);
    free (ops.at);

    return (val_t){ opnd (v_copy, placeof (l)), ty_tree };
}

/* Return the value of `name!(arguments)`.  */
static val_t
macro (node_t n, type_t want)
{
    static uint32_t depth;
    const tree_t *x = N (n);
    const char *name = N (x->a)->c ? "" : textof (N (x->a)->a);
    sym_t rest;

    needs (g->env.feats, bit (i_macro), x->pos);

    if (!strcmp (name, "assert") && countof (x->b) == 1)
    {
        ensurethat (exprto (itemof (x->b, 0), ty_bool), y_assert, x->pos);

        return (val_t){ 0, ty_unit };
    }

    if (!strcmp (name, "panic") && !countof (x->b))
    {
        ensurethat (number (ty_bool, 0), y_panic, x->pos);
        stop (e_stop);

        return (val_t){ 0, ty_never };
    }

    decl_t d = pathof (x->a, &g->env, &rest, NULL);

    if (!d || rest || D (d)->kind != n_fn || !N (D (d)->node)->ismacro)
        fail (x->pos, "there is no macro `%s`", textof (N (x->a)->a));

    if (countof (x->b) != countof (N (D (d)->node)->c))
        fail (x->pos, "`%s` has %u parameters", textof (D (d)->name),
              countof (N (D (d)->node)->c));

    if (depth > 64)
        fail (x->pos, "macros call one another too deeply");

    trap_t t;
    val_t v = { 0, 0 };

    depth++;

    if (!trapped (&t))
    {
        untrap (&t);
        depth--;
        note (x->pos, "in this call of the macro `%s`", textof (D (d)->name));
        leave ();
    }

    node_t made = expand (instof (d, 0, 0), x->b, x->pos);

    v = expr (made, want);
    untrap (&t);
    depth--;

    return v;
}

/* Statements and blocks.  */

/* Declare the names of a let.  */
static void
let (node_t n)
{
    const tree_t *x = N (n), *y = N (x->a);
    type_t t = x->b ? resolve (x->b, &g->env) : 0;

    if (!x->c)
    {
        if (y->kind != n_bind)
            fail (x->pos, "a pattern needs a value");

        uint32_t l = temp (t, x->pos), p = placeof (l);

        M->locals.at[l].name = y->a;
        M->locals.at[l].ismut = y->op;
        M->locals.at[l].islate = true;
        put (s_dead, x->pos)->place = p;
        bindname (y->a, y->extra, l);

        return;
    }

    val_t v = t ? exprto (x->c, t) : expr (x->c, 0);

    if (v.t == ty_never)
        v = (val_t){ 0, t ? t : ty_unit };

    if (y->kind == n_bind)
    {
        /* A value that nobody else can name becomes the variable.  */
        uint32_t l = 0;

        if (v.o && kindof (v.o) != v_const && istemp (indexof (v.o)))
            l = M->places.at[indexof (v.o)].local;

        if (!l || M->locals.at[l].isborrowed || M->locals.at[l].type != v.t)
        {
            l = temp (v.t, x->pos);
            storeto (placeof (l), v, x->pos);
        }

        M->locals.at[l].name = y->a;
        M->locals.at[l].pos = y->pos;
        M->locals.at[l].ismut = y->op;
        bindname (y->a, y->extra, l);

        return;
    }

    if (!iscertain (x->a, v.t))
        fail (y->pos, "this pattern does not cover all values; use `if let`");

    uint32_t l = keep (v, x->pos);
    bool ismoved = ismoving (x->a, v.t);

    M->locals.at[l].isapart = ismoved;
    bindall (x->a, placeof (l), ismoved);
}

/* Run what is behind the attributes of N.  If ISPLACE is not NULL, it gets a
   place if there is one.  */
static val_t
with (node_t n, type_t want, uint32_t *isplace)
{
    const tree_t *x = N (n);
    uint32_t granted = g->granted;
    feats_t feats = g->env.feats;
    val_t v = { 0, ty_unit };

    each (a, x->a)
    {
        const char *name = textof (N (a)->a);

        if (!strcmp (name, "unsafe"))
        {
            uint32_t set = featset (a);

            if (set & ~f_unsafe)
                fail (N (a)->pos, "this is no unsafe capability");

            needs (g->env.feats, set, N (a)->pos);
            g->granted |= set;
        }
        else if (strcmp (name, "enable") && strcmp (name, "disable")
                 && strcmp (name, "forbid"))
            fail (N (a)->pos, "`%s` has no meaning here", name);
    }

    g->env.feats = scoped (feats, x->a);

    /* What is forbidden now is not granted by something around this.  */
    g->granted &= g->env.feats.on | ~f_unsafe;

    uint8_t kind = N (x->b)->kind;

    if (kind == n_let)
        let (x->b);
    else if (isplace
             && (kind == n_deref || kind == n_field || kind == n_index
                 || kind == n_name))
        *isplace = place (x->b);
    else
        v = expr (x->b, want);

    g->granted = granted;
    g->env.feats = feats;

    return v;
}

/* Drop the value V of a statement.  */
static void
discard (val_t v, uint32_t pos)
{
    /* It ends with the scope, as all others do.  */
    if (v.o && kindof (v.o) == v_move)
        keep (v, pos);
}

static val_t
block (node_t n, type_t want)
{
    const tree_t *x = N (n);
    feats_t feats = g->env.feats;
    val_t v = { 0, ty_unit };

    g->env.feats = scoped (feats, x->c);
    enter ();

    bool isleft = false;

    each (s, x->a)
    {
        const tree_t *y = N (s);

        if (y->kind == n_let)
            let (s);
        else
        {
            v = expr (y->kind == n_do ? y->a : s, 0);
            isleft |= v.t == ty_never;
            discard (v, y->pos);
        }
    }

    v = (val_t){ 0, isleft ? ty_never : ty_unit };

    if (x->b)
    {
        v = expr (x->b, want);

        if (want)
            v = coerce (v, want, pos_ (x->b));

        if (isleft)
            v = (val_t){ 0, ty_never };
    }

    v = quitwith (v, x->b ? pos_ (x->b) : x->d, x->d);
    g->env.feats = feats;

    return v;
}

/* Put V into the local *L, which begins as 0, and go to END.  T is the type
   of all values that meet there.  */
static void
meet (val_t v, uint32_t *l, type_t *t, uint32_t end, uint32_t pos)
{
    if (v.t != ty_never)
    {
        if (!*t || *t == ty_never)
            *t = v.t;

        v = coerce (v, *t, pos);

        if (!*l && !isempty (*t))
            *l = addlocal (M, *t, 0, pos);

        if (*l)
            storeto (placeof (*l), v, pos);
    }

    jump (end);
}

static val_t
choose (node_t n, type_t want)
{
    const tree_t *x = N (n);
    uint32_t yes = addblock (M), no = addblock (M), end = addblock (M), l = 0;
    type_t t = x->c ? want : ty_unit;

    enter ();
    cond (x->a, yes, no);
    g->cur = yes;
    meet (expr (x->b, t), &l, &t, end, pos_ (x->b));
    g->cur = no;

    if (x->c)
        meet (expr (x->c, t), &l, &t, end, pos_ (x->c));
    else
        jump (end);

    g->cur = end;
    quit (x->pos);

    if (l)
    {
        push (&g->owned, l);

        return loadfrom (placeof (l), x->pos);
    }

    return (val_t){ 0, t ? t : ty_never };
}

/* Begin a loop whose `continue` goes to NEXT.  */
static void
openloop (uint32_t next, uint32_t end, bool isloop, type_t want)
{
    push (&g->loops, (struct loop){ .next = next,
                                    .end = end,
                                    .depth = g->scopes.n,
                                    .isloop = isloop,
                                    .want = want });
}

static val_t
whileloop (node_t n)
{
    const tree_t *x = N (n);
    uint32_t head = addblock (M), body = addblock (M), no = addblock (M);
    uint32_t end = addblock (M);

    jump (head);
    openloop (head, end, false, 0);
    g->cur = head;
    enter ();
    cond (x->a, body, no);
    g->cur = body;
    discard (exprto (x->b, ty_unit), x->pos);
    leavescopes (g->scopes.n - 2, x->pos);
    jump (head);
    g->cur = no;
    quit (x->pos);
    jump (end);
    g->cur = end;
    g->loops.n--;

    return (val_t){ 0, ty_unit };
}

static val_t
endless (node_t n, type_t want)
{
    const tree_t *x = N (n);
    uint32_t head = addblock (M), end = addblock (M);

    jump (head);
    openloop (head, end, true, want);
    g->cur = head;
    exprto (x->a, ty_unit);
    jump (head);
    g->cur = end;

    struct loop l = g->loops.at[--g->loops.n];

    if (l.result)
    {
        push (&g->owned, l.result);

        return loadfrom (placeof (l.result), x->pos);
    }

    return (val_t){ 0, l.isleft ? ty_unit : ty_never };
}

/* Run the body of the loop N for the number in the local AT from LOW to before
   HIGH, or to HIGH if ISUPTO.  If LIST is not 0, the name is its element.  */
static void
count (node_t n, val_t low, val_t high, bool isupto, uint32_t list, bool ismut)
{
    const tree_t *x = N (n), *name = N (x->a);
    uint32_t pos = x->pos, head = addblock (M), body = addblock (M);
    uint32_t next = addblock (M), end = addblock (M);
    type_t t = low.t;

    /* The counter gets a local of its own, so the body cannot change it.  */
    uint32_t at = temp (t, pos);

    storeto (placeof (at), low, pos);
    high = hold (high, pos);
    M->locals.at[at].ismut = true;
    jump (head);
    openloop (next, end, false, 0);
    g->cur = head;

    val_t now = { opnd (v_copy, placeof (at)), t };

    branch (operate (isupto ? o_le : o_lt, now, high, ty_bool, pos), body, end);
    g->cur = body;
    enter ();

    if (list)
    {
        /* The length is that of the loop, so there is nothing to check.  */
        uint32_t i = temp (t, pos), p = deref (placeof (list));

        storeto (placeof (i), (val_t){ opnd (v_copy, placeof (at)), t }, pos);
        p = stepto (p, p_index, i, T (placetype (p))->of);
        now = refto (p, ismut, pos);
    }
    else
        now.o = opnd (v_copy, placeof (at));

    if (name->kind == n_bind)
    {
        uint32_t l = temp (now.t, name->pos);

        storeto (placeof (l), now, pos);
        M->locals.at[l].name = name->a;
        M->locals.at[l].ismut = name->op;
        bindname (name->a, name->extra, l);
    }
    else if (iscertain (x->a, now.t))
        bindall (x->a, placeof (keep (now, pos)), false);
    else
        fail (name->pos, "this pattern does not cover all values");

    exprto (x->c, ty_unit);
    quit (pos);
    jump (next);
    g->cur = next;

    if (isupto)
    {
        /* The last number may be the largest of its type.  */
        uint32_t more = addblock (M);

        now.t = t;
        now.o = opnd (v_copy, placeof (at));
        branch (operate (o_lt, now, high, ty_bool, pos), more, end);
        g->cur = more;
    }

    now = (val_t){ opnd (v_copy, placeof (at)), t };

    /* This cannot overflow, as it is below HIGH.  */
    storeto (placeof (at), operate (o_add, now, number (t, 1), t, pos), pos);
    jump (head);
    g->cur = end;
    g->loops.n--;
}

static node_t tryof (type_t t);

/* Run a loop over what the function `next` of an object returns.  */
static void
iterate (node_t n, uint32_t object, decl_t d)
{
    const tree_t *x = N (n);
    uint32_t pos = x->pos, head = addblock (M), body = addblock (M);
    uint32_t no = addblock (M), end = addblock (M);

    jump (head);
    openloop (head, end, false, 0);
    g->cur = head;
    enter ();

    val_t v = call (d, placetype (object), 0, again (object), 0, 0, pos);

    if (!tryof (v.t)
        || countof (T (itemof (layout (v.t)->fields, 0))->args) != 1)
        fail (pos, "`next` returns an enum with `#[try]`, whose first variant "
                   "has one value");

    uint32_t l = keep (v, pos), tag = temp (tagof (v.t), pos);
    uint32_t dst = placeof (tag), from = placeof (l);
    stmt_t *s = put (s_tag, pos);

    s->dst = dst;
    s->place = from;

    val_t is = { opnd (v_copy, placeof (tag)), tagof (v.t) };
    type_t parts = itemof (T (v.t)->fields, 0),
           of = itemof (T (parts)->args, 0);

    branch (operate (o_eq, is, number (is.t, itemof (T (v.t)->numbers, 0)),
                     ty_bool, pos),
            body, no);
    g->cur = body;
    enter ();

    uint32_t p
        = stepto (stepto (placeof (l), p_variant, 0, parts), p_field, 0, of);

    if (!iscertain (x->a, of))
        fail (pos_ (x->a), "this pattern does not cover all values");

    if (!layout (of)->iscopy)
    {
        /* The value leaves the enum, of which nothing else is left.  */
        uint32_t whole = temp (v.t, pos), item = temp (of, pos);

        storeto (placeof (whole), loadfrom (placeof (l), pos), pos);
        M->locals.at[whole].isapart = true;
        p = stepto (stepto (placeof (whole), p_variant, 0, parts), p_field, 0,
                    of);
        storeto (placeof (item), (val_t){ opnd (v_move, p), of }, pos);
        p = placeof (item);
    }

    bool ismoved = ismoving (x->a, of);

    if (ismoved)
        M->locals.at[M->places.at[p].local].isapart = true;

    bindall (x->a, p, ismoved);
    exprto (x->c, ty_unit);
    quit (pos);
    leavescopes (g->scopes.n - 2, pos);
    jump (head);
    g->cur = no;
    quit (pos);
    jump (end);
    g->cur = end;
    g->loops.n--;
}

static val_t
forloop (node_t n)
{
    const tree_t *x = N (n), *y = N (x->b);
    uint32_t pos = x->pos;
    val_t done = { 0, ty_unit };

    enter ();

    if (y->kind == n_range)
    {
        needs (g->env.feats, bit (i_range), y->pos);

        val_t low, high;

        if (isopen (y->a) && !isopen (y->b))
        {
            high = expr (y->b, 0);
            low = expr (y->a, baseof (high.t));
        }
        else
        {
            low = expr (y->a, 0);
            low = hold (low, pos);
            high = expr (y->b, baseof (low.t));
        }

        low = coerce (low, baseof (low.t), pos);
        high = coerce (high, low.t, pos_ (y->b));

        if (T (low.t)->kind != t_int)
            fail (y->pos, "a range has integers");

        count (n, low, high, y->op, 0, false);
        quit (pos);

        return done;
    }

    uint32_t p = place (x->b);
    type_t t = baseof (placetype (p));

    if (T (t)->kind == t_range)
    {
        val_t low = hold (
            loadfrom (stepto (again (p), p_field, 0, T (t)->of), pos), pos);
        val_t high
            = hold (loadfrom (stepto (p, p_field, 1, T (t)->of), pos), pos);

        count (n, low, high, false, 0, false);
        quit (pos);

        return done;
    }

    uint8_t kind = T (t)->kind == t_ref ? T (T (t)->of)->kind : 0;

    if (kind == t_slice || kind == t_array)
    {
        bool ismut = T (t)->ismut;
        val_t all
            = coerce (loadfrom (p, pos),
                      typeref (typeslice (T (T (t)->of)->of), ismut), pos);
        uint32_t l = temp (all.t, pos);

        storeto (placeof (l), all, pos);

        val_t len = lengthof (deref (placeof (l)), pos);

        count (n, number (ty_usize, 0), len, false, l, ismut);
        quit (pos);

        return done;
    }

    decl_t d = methodof (t, symof ("next"));

    if (!d)
        fail (pos_ (x->b), "`%s` cannot be the values of a loop%s",
              typetext (t),
              kind || T (t)->kind != t_array ? "" : "; borrow it");

    uint32_t l = keep (loadfrom (p, pos), pos);

    if (M->locals.at[l].name)
        fail (pos, "this cannot be the values of a loop");

    M->locals.at[l].ismut = true;
    iterate (n, placeof (l), d);
    quit (pos);

    return done;
}

/* Leave the function with V.  */
static void
leavewith (val_t v, uint32_t pos)
{
    type_t t = M->locals.at[0].type;

    v = coerce (v, t, pos);

    decl_t d = F (g->inst)->decl;

    if (d && attrof (D (d)->attrs, "post") && !isempty (t))
    {
        struct outside o = inside (g->env, 1, y_post, pos);
        uint32_t i = 1;

        each (p, N (D (d)->node)->c) bindname (N (p)->a, 0, i++);

        uint32_t l = keep (v, pos);

        bindname (symof ("result"), 0, l);
        requireall (D (d)->attrs, "post");
        back (o);
        v = loadfrom (placeof (l), pos);
    }

    if (!isempty (t))
        storeto (placeof (0), v, pos);

    leavescopes (0, pos);
    stop (e_return);
}

/* Return the attribute `try` of the enum T, or 0.  */
static node_t
tryof (type_t t)
{
    t = baseof (t);

    if (T (t)->kind != t_enum)
        return 0;

    node_t a = attrof (D (T (t)->decl)->attrs, "try");

    if (a && countof (layout (t)->fields) != 2)
        fail (N (a)->pos, "an enum with `#[try]` has two variants");

    return a;
}

/* Return what the first variant of N has, or leave with its second one.  */
static val_t
attempt (node_t n)
{
    const tree_t *x = N (n);
    val_t v = expr (x->a, 0);
    type_t t = v.t, to = M->locals.at[0].type;
    uint32_t pos = x->pos;

    if (!tryof (t))
        fail (pos, "`?` needs an enum with `#[try]`, and not `%s`",
              typetext (t));

    if (T (to)->decl != T (t)->decl)
        fail (pos, "`?` leaves with a `%s`, but the function returns `%s`",
              typetext (t), typetext (to));

    uint32_t l = keep (v, pos), good = addblock (M), bad = addblock (M);
    uint32_t tag = temp (tagof (t), pos), dst = placeof (tag);
    uint32_t from = placeof (l);
    stmt_t *s = put (s_tag, pos);

    s->dst = dst;
    s->place = from;

    val_t is = { opnd (v_copy, placeof (tag)), tagof (t) };

    branch (operate (o_eq, is, number (is.t, itemof (T (t)->numbers, 0)),
                     ty_bool, pos),
            good, bad);

    /* Both ways take the value apart, so a new local has it.  */
    bool iscopy = layout (t)->iscopy;
    uint32_t whole = l;

    for (int i = 1; i >= 0; i--)
    {
        type_t parts = itemof (T (t)->fields, i);
        uint32_t count = countof (T (parts)->args);
        val_t values[count + 1];

        g->cur = i ? bad : good;

        if (!iscopy)
        {
            whole = addlocal (M, t, 0, pos);
            M->locals.at[whole].isapart = true;
            storeto (placeof (whole), (val_t){ opnd (v_move, placeof (l)), t },
                     pos);
        }

        for (uint32_t k = 0; k < count; k++)
        {
            type_t of = itemof (T (parts)->args, k);
            uint32_t p = stepto (stepto (placeof (whole), p_variant, i, parts),
                                 p_field, k, of);

            values[k]
                = isempty (of)
                      ? (val_t){ 0, of }
                      : (val_t){
                            opnd (layout (of)->iscopy ? v_copy : v_move, p), of
                        };
        }

        if (i)
        {
            const list_t want = T (itemof (layout (to)->fields, 1))->args;

            for (uint32_t k = 0; k < count; k++)
                values[k] = coerce (values[k], itemof (want, k), pos);

            leavewith (make (to, 1, values, count, pos), pos);
        }
        else if (count > 1)
            fail (pos, "the first variant has more than one value");
        else if (!count)
            return (val_t){ 0, ty_unit };
        else if (values[0].o)
        {
            uint32_t p = temp (values[0].t, pos);

            storeto (placeof (p), values[0], pos);

            return loadfrom (placeof (p), pos);
        }
        else
            return values[0];
    }

    return v;
}

/* Assign.  */
static val_t
set (node_t n)
{
    const tree_t *x = N (n);
    val_t v;
    uint32_t to;

    if (x->op)
    {
        to = place (x->a);

        val_t now = loadfrom (again (to), x->pos);

        if (!isquiet (x->b))
            now = hold (now, x->pos);

        bool isshift = x->op - 1 == o_shl || x->op - 1 == o_shr;

        v = binary ((op_t)(x->op - 1), now,
                    expr (x->b, isshift && !isopen (x->b) ? 0 : baseof (now.t)),
                    x->pos);
        v = coerce (v, placetype (to), x->pos);
    }
    else if (N (x->a)->kind == n_name && !strcmp (textof (N (x->a)->a), "_"))
    {
        discard (expr (x->b, 0), x->pos);

        return (val_t){ 0, ty_unit };
    }
    else if (isquiet (x->a))
    {
        to = place (x->a);
        v = exprto (x->b, placetype (to));

        /* The first value tells the type of a name without one.  */
        if (!placetype (to) && v.t != ty_never)
        {
            M->locals.at[M->places.at[to].local].type = v.t;
            M->places.at[to].type = v.t;
        }
    }
    else
    {
        to = place (x->a);
        v = hold (exprto (x->b, placetype (to)), x->pos);
    }

    /* The first value of a name that is not `mut` is checked in own.c.  */
    if (M->places.at[to].n || !M->locals.at[M->places.at[to].local].islate)
        needsmut (to, x->pos);

    if (placetype (to) && layout (placetype (to))->isdrop)
    {
        uint32_t old = again (to);
        stmt_t *s = put (s_drop, x->pos);

        s->place = old;
        s->op = 1;
    }

    storeto (again (to), v, x->pos);
    guard (to, false, x->pos);

    return (val_t){ 0, ty_unit };
}

/* Values.  */

/* Return the constant that is in blob B.  */
static val_t
constant (uint32_t b, type_t t)
{
    constant_t c = { .type = t };
    const void *at = blobs.at[b].at;

    if (isempty (t))
        return (val_t){ 0, t };

    if (T (baseof (t))->kind == t_ref)
    {
        /* Only a text can be in a constant.  */
        struct
        {
            const char *at;
            uint64_t n;
        } text;

        memcpy (&text, at, sizeof text);
        c.kind = c_text;
        c.a = intern (text.at, text.n);
    }
    else if (isscalar (t))
        memcpy (&c.bits, at, layout (t)->size);
    else
    {
        c.kind = c_blob;
        c.a = b;
    }

    if (T (baseof (t))->kind == t_int)
        c.bits = wrap (baseof (t), c.bits);

    return (val_t){ addconst (M, c), t };
}

/* Return the value of the path N.  */
static val_t
named (node_t n, type_t want)
{
    const tree_t *x = N (n);
    uint32_t l = findname (n);

    if (l)
        return loadfrom (placeof (l), x->pos);

    if (!x->c)
        each (y, g->env.names) if (N (y)->a == x->a && g->env.args)
        {
            const typeinfo_t *t = T (itemof (g->env.args, i_y));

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
    {
        valueof (d);

        type_t t = typeref (D (d)->type, false);

        constant_t c = { .type = t, .kind = c_static, .a = d };
        val_t v = { addconst (M, c), t };

        /* As a value it is read, and as a place it is this reference.  */
        return v;
    }

    return apply (n, 0, false, false, want, x->pos);
}

/* Return the text of a float as the bits of the type T.  */
static uwide_t
floatbits (const char *text, type_t t)
{
    uwide_t bits = 0;

    switch (t)
    {
    case ty_f16:
    {
        _Float16 v = (_Float16)strtod (text, NULL);

        memcpy (&bits, &v, sizeof v);
        break;
    }
    case ty_f32:
    {
        float v = strtof (text, NULL);

        memcpy (&bits, &v, sizeof v);
        break;
    }
    case ty_f64:
    {
        double v = strtod (text, NULL);

        memcpy (&bits, &v, sizeof v);
        break;
    }
    case ty_f80:
    {
        long double v = strtold (text, NULL);

        memcpy (&bits, &v, 10);
        break;
    }
    case ty_f128:
    {
        _Float128 v = strtof128 (text, NULL);

        memcpy (&bits, &v, sizeof v);
        break;
    }
    }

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

        for (uint32_t k = i + 1; k < count; k++)
            if (!isquiet (itemof (x->a, k)))
            {
                v[i] = hold (v[i], x->pos);
                break;
            }
    }

    if (!istuple && !of)
        fail (x->pos, "nothing tells the type of this empty array");

    type_t t
        = istuple ? typetuple (listof (types_, count)) : typearray (of, count);

    layout (t);

    return make (t, 0, v, count, x->pos);
}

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
        uint8_t kind = N (x->a)->kind;
        bool isnew = kind == n_array || kind == n_repeat || kind == n_int
                     || kind == n_float || kind == n_tuple || kind == n_new;
        uint32_t p
            = isnew ? placeof (keep (expr (x->a, of), pos)) : place (x->a);

        if (of && T (placetype (p))->isopen && T (of)->kind == t_int)
            settype (placetype (p), of);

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

        const tree_t *y = N (x->b);
        uint64_t n_ = 0;
        bool isknown = false;

        if (y->kind == n_name && !y->c)
            each (p, g->env.names) if (N (p)->a == y->a && g->env.args)
            {
                n_ = T (itemof (g->env.args, i_p))->value;
                isknown = true;
            }

        if (!isknown)
            n_ = numberof (x->b, ty_usize, &g->env);

        if (!layout (v.t)->iscopy)
            fail (pos, "`%s` cannot be copied into all elements",
                  typetext (v.t));

        type_t t = typearray (v.t, n_);

        layout (t);

        uint32_t l = temp (t, pos), dst = placeof (l);
        stmt_t *s = put (s_fill, pos);

        s->dst = dst;
        s->a = v.o;

        return loadfrom (placeof (l), pos);
    }

    case n_block:
        return block (n, want);

    case n_with:
        return with (n, want, NULL);

    case n_do:
        return expr (x->a, 0);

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
    {
        if (!g->loops.n)
            fail (pos, "this is not in a loop");

        struct loop *l = g->loops.at + g->loops.n - 1;
        val_t v = { 0, ty_unit };

        if (x->kind == n_break && x->a)
        {
            if (!l->isloop)
                fail (pos, "only `loop` has a value");

            v = expr (x->a, l->want);
            l = g->loops.at + g->loops.n - 1;

            if (!l->want)
                l->want = v.t;

            v = coerce (v, l->want, pos);

            if (!l->result && !isempty (v.t))
                l->result = addlocal (M, v.t, 0, pos);

            if (l->result)
                storeto (placeof (l->result), v, pos);
        }
        else if (x->kind == n_break && l->result)
            fail (pos, "this `break` needs a value, as another one has");

        l->isleft |= x->kind == n_break;

        uint32_t to = x->kind == n_break ? l->end : l->next;

        leavescopes (l->depth, pos);
        jump (to);
        g->cur = addblock (M);

        return (val_t){ 0, ty_never };
    }

    case n_return:
    {
        type_t t = M->locals.at[0].type;

        leavewith (x->a ? expr (x->a, t) : (val_t){ 0, ty_unit }, pos);

        return (val_t){ 0, ty_never };
    }

    case n_is:
        fail (pos, "`let` as a condition belongs directly into `if` or "
                   "`while`");
    }

    fail (pos, "this is not a value");
}

val_t
expr (node_t n, type_t want)
{
    here = pos_ (n);

    val_t v = value (n, want);

    v.t = real (v.t);

    /* This also finds types that nobody wrote here.  */
    needs (g->env.feats, T (v.t)->feats, pos_ (n));

    return v;
}

/* Functions.  */

/* Begin the function I, whose result is a T.  */
static struct gen *
begin (inst_t i, env_t e, type_t t)
{
    struct gen *new = calloc (1, sizeof *new);

    if (!new)
        die ("there is no memory");

    new->before = g;
    new->inst = i;
    new->env = e;
    new->m = F (i)->mir = take (sizeof (mir_t));
    g = new;
    push (&M->places, (place_t){ 0 });
    push (&M->constants, (constant_t){ 0 });
    push (&M->lists, 0);
    push (&M->blocks, (block_t){ 0 });
    addlocal (M, t, 0, 0);
    g->cur = addblock (M);
    enter ();

    return g;
}

/* Give all numbers without a type an end, now that all their uses are known. */
static void
closetypes (void)
{
    for (uint32_t i = 0; i < M->locals.n; i++)
        M->locals.at[i].type
            = M->locals.at[i].type ? fixed (M->locals.at[i].type) : ty_unit;

    for (uint32_t i = 1; i < M->places.n; i++)
    {
        place_t *p = M->places.at + i;

        p->type = p->n ? fixed (p->type) : M->locals.at[p->local].type;
    }

    for (uint32_t i = 1; i < M->constants.n; i++)
    {
        constant_t *c = M->constants.at + i;

        if (!T (c->type)->isopen)
            continue;

        c->type = fixed (c->type);

        if (wrap (c->type, c->bits) != c->bits)
            fail (c->a, "this number is not a `%s`", typetext (c->type));
    }
}

/* Forget the function in work.  */
static void
finish (void)
{
    struct gen *old = g;

    g = old->before;
    free (old->vars.at);
    free (old->loops.at);
    free (old->owned.at);
    free (old->scopes.at);
    free (old);
}

/* Make the function that drops what its parameter points to.  */
static void
makeglue (inst_t i)
{
    type_t t = F (i)->glue;
    env_t e = { .feats = { ~0u, 0 }, .mod = 1 };

    begin (i, e, ty_unit);
    g->granted = f_unsafe;

    uint32_t p = addlocal (M, typeptr (t, true), 0, 0);
    const typeinfo_t *x = layout (t);

    M->locals.at[p].isparam = true;

#define target() deref (placeof (p))

    if (x->isown)
    {
        val_t v = refto (target (), true, 0);

        callinst (instof (dropof (t), t, x->args), &v, 1, 0);
    }

    if (x->kind == t_struct || x->kind == t_tuple)
        each (f, x->fields) if (layout (f)->isdrop)
        {
            uint32_t at = stepto (target (), p_field, i_f, f);

            put (s_drop, 0)->place = at;
        }

    if (x->kind == t_enum)
    {
        uint32_t tag = temp (tagof (t), 0), dst = placeof (tag);
        uint32_t from = target ();
        stmt_t *s = put (s_tag, 0);

        s->dst = dst;
        s->place = from;

        each (v, x->fields)
        {
            if (!layout (v)->isdrop)
                continue;

            uint32_t yes = addblock (M), no = addblock (M);
            val_t is = { opnd (v_copy, placeof (tag)), tagof (t) };

            branch (operate (o_eq, is, number (is.t, itemof (x->numbers, i_v)),
                             ty_bool, 0),
                    yes, no);
            g->cur = yes;

            each (f, T (v)->args) if (layout (f)->isdrop)
            {
                uint32_t at = stepto (stepto (target (), p_variant, i_v, v),
                                      p_field, i_f, f);

                put (s_drop, 0)->place = at;
            }

            jump (no);
            g->cur = no;
        }
    }

    if (x->kind == t_array && x->value)
    {
        /* All elements, one after another.  */
        uint32_t at = temp (ty_usize, 0), head = addblock (M);
        uint32_t body = addblock (M), end = addblock (M);

        storeto (placeof (at), number (ty_usize, 0), 0);
        jump (head);
        g->cur = head;

        val_t now = { opnd (v_copy, placeof (at)), ty_usize };

        branch (operate (o_lt, now, number (ty_usize, x->value), ty_bool, 0),
                body, end);
        g->cur = body;

        uint32_t element = stepto (target (), p_index, at, x->of);

        put (s_drop, 0)->place = element;
        now.o = opnd (v_copy, placeof (at));
        storeto (placeof (at),
                 operate (o_add, now, number (ty_usize, 1), ty_usize, 0), 0);
        jump (head);
        g->cur = end;
    }

#undef target

    M->blocks.at[g->cur].end = e_return;
    finish ();
}

void
generate (inst_t i)
{
    instinfo_t *f = F (i);

    if (f->glue)
    {
        makeglue (i);
        return;
    }

    if (f->expr)
    {
        begin (i, f->env, f->result);
        leavewith (expr (f->expr, f->result), pos_ (f->expr));
        closetypes ();
        finish ();
        return;
    }

    decl_t d = f->decl;
    const tree_t *x = N (D (d)->node);
    env_t e = envof (d, f->self, f->args);
    node_t body = itemof (x->d, 1);

    begin (i, e, f->result);

    each (p, x->c)
    {
        uint32_t l = addlocal (M, itemof (f->params, i_p), N (p)->a, pos_ (p));

        M->locals.at[l].isparam = true;
        M->locals.at[l].ismut = N (p)->op;
        push (&g->owned, l);
        bindname (N (p)->a, N (p)->extra, l);
    }

    /* What callers have made sure of.  */
    if (attrof (D (d)->attrs, "pre"))
    {
        uint32_t locals[countof (x->c) + 1];

        each (p, x->c) locals[i_p] = i_p + 1;

        struct outside o = inside (e, 2, y_pre, x->pos);

        bindparams (d, locals);
        requireall (D (d)->attrs, "pre");
        back (o);
    }

    each (p, x->c)
    {
        type_t t = itemof (f->params, i_p);
        uint32_t at = placeof (i_p + 1);

        if (T (t)->kind == t_ref)
        {
            at = deref (at);
            t = T (t)->of;
        }

        if (hasinv (t))
            invariant (at, 2, 0);
    }

    leavewith (expr (body, f->result), pos_ (N (body)->b ? N (body)->b : body));
    closetypes ();
    finish ();
}

/* Instances.  */

/* The loans of all parameters are in one number.  */
#define mostparams 60

/* A function that needs itself with ever larger types has a longer name each
   time.  */
#define mostname 8000

inst_t
instof (decl_t d, type_t self, list_t args)
{
    static map_t known;
    uint64_t key = hashof (&d, sizeof d, self);

    each (a, args) key = hashof (&a, sizeof a, key);

    uint32_t *at = mapat (&known, key | 1);

    if (*at)
        return *at;

    inst_t i = *at = insts.n++;
    instinfo_t *f = F (i);
    const tree_t *x = N (D (d)->node);
    env_t e = envof (d, self, args);
    uint32_t n = countof (x->c), params[n + 1];
    const char *text = "";

    f->state = st_bad;

    for (uint32_t k = 0; k < n; k++)
    {
        params[k] = resolve (N (itemof (x->c, k))->b, &e);

        uint8_t kind = T (params[k])->kind;

        if (kind == t_slice || kind == t_str || kind == t_value)
            fail (pos_ (itemof (x->c, k)), "a parameter needs a known size");

        layout (params[k]);
    }

    f->decl = d;
    f->self = e.self;
    f->args = args;
    f->params = listof (params, n);
    f->result = itemof (x->d, 0) ? resolve (itemof (x->d, 0), &e) : ty_unit;
    layout (f->result);
    f->isextern = D (d)->isextern;
    f->isinline = attrof (D (d)->attrs, "inline");

    for (uint32_t k = D (d)->nimpl; k < countof (args); k++)
        text = print ("%s%s%s", text, *text ? ", " : "",
                      typetext (itemof (args, k)));

    if (f->isextern || attrof (D (d)->attrs, "export"))
        f->name = textof (D (d)->name);
    else if (e.self && D (d)->impl)
        f->name = print ("%s::%s", typetext (e.self), textof (D (d)->name));
    else
        f->name = declpath (d);

    if (*text)
        f->name = print ("%s<%s>", f->name, text);

    if (strlen (f->name) > mostname)
        fail (x->pos, "this function needs itself with ever larger types");

    if (n > mostparams)
        fail (x->pos, "a function has at most %d parameters", mostparams);

    if (f->isextern)
    {
        f->lends = ~UINT64_C (0);

        for (uint32_t k = 0; k <= n; k++)
        {
            type_t t = k < n ? params[k] : f->result;

            if (!isempty (t) && (!isscalar (t) || isfat (t)))
                fail (x->pos, "a function of another language only takes and "
                              "returns numbers and pointers");
        }

        f->effects = ef_panic | ef_alloc | ef_write | ef_other;

        if (attrof (D (d)->attrs, "pure"))
            f->effects &= ~(ef_write | ef_other);

        if (attrof (D (d)->attrs, "no_alloc"))
            f->effects &= ~ef_alloc;

        if (attrof (D (d)->attrs, "no_panic"))
            f->effects &= ~ef_panic;
    }

    f->state = f->isextern ? st_done : st_new;

    return i;
}

inst_t
glueof (type_t t)
{
    static map_t known;
    uint32_t *at = mapat (&known, t);

    if (*at)
        return *at;

    inst_t i = *at = insts.n++;
    uint32_t p = typeptr (t, true);

    *F (i) = (instinfo_t){ .glue = t,
                           .params = listof (&p, 1),
                           .result = ty_unit,
                           .name = print ("drop %s", typetext (t)) };

    return i;
}

void
ensure (inst_t i, uint8_t state)
{
    static uint32_t depth;
    instinfo_t *f = F (i);

    if (f->state == st_bad)
        leave ();

    if (f->state >= state || f->state == st_work)
        return;

    struct gen *before = g;
    uint32_t level = depth;
    uint8_t from = f->state;
    trap_t t;

    if (depth > 2000)
        fail (0, "functions need one another too deeply, up to `%s`", f->name);

    if (!trapped (&t))
    {
        while (g != before)
            finish ();

        untrap (&t);
        depth = level;
        F (i)->state = st_bad;
        leave ();
    }

    depth++;
    f->state = st_work;

    if (from == st_new)
    {
        generate (i);
        flow (f->mir);
        own (i);
        f->state = st_owned;
    }

    if (state == st_done)
    {
        ssa (f->mir);
        prove (i);
        sweep (f->mir);
        f->state = st_done;
    }

    depth--;
    untrap (&t);
}

/* Return a blob with the value of N, a T in the environment E.  */
static uint32_t
compute (node_t n, type_t t, const env_t *e)
{
    inst_t i = insts.n++;

    *F (i)
        = (instinfo_t){ .expr = n, .env = *e, .result = t, .name = "constant" };

    const typeinfo_t *x = layout (t);
    void *to = take (x->size + 16);

    ensure (i, st_done);
    evaluate (i, NULL, to, pos_ (n));
    blobs.at[blobs.n] = (blob_t){ to, x->size, x->align };

    return blobs.n++;
}

uint64_t
numberof (node_t n, type_t t, const env_t *e)
{
    const tree_t *x = N (n);
    uint64_t v = 0;

    if (T (baseof (t))->kind != t_int && t != ty_bool)
        fail (x->pos, "only integers and bool can be here");

    if (T (baseof (t))->bits > 64)
        fail (x->pos, "at most 64 bits can be here");

    if (x->kind == n_int && !x->b && ints.at[x->a] <= (uwide_t)typemax (t))
        return ints.at[x->a];

    const blob_t *b = blobs.at + 0;
    uint32_t i = compute (n, t, e);

    b = blobs.at + i;
    memcpy (&v, b->at, b->size);

    return wrap (baseof (t), v);
}

uint32_t
valueof (decl_t d)
{
    declinfo_t *i = D (d);
    const tree_t *x = N (i->node);
    env_t e = { .mod = i->mod, .feats = i->feats };

    if (i->state == 2)
        return i->blob;

    if (i->state == 1)
        fail (x->pos, "the value of `%s` needs itself", declpath (d));

    /* Its error is already there.  */
    if (i->state == 3)
        leave ();

    trap_t trap;

    if (!trapped (&trap))
    {
        untrap (&trap);
        i->state = 3;
        leave ();
    }

    i->state = 1;
    i->type = resolve (x->b, &e);

    const typeinfo_t *t = layout (i->type), *b = T (baseof (i->type));

    if ((t->hasref && (b->kind != t_ref || T (b->of)->kind != t_str))
        || t->isdrop || b->kind == t_ptr || b->kind == t_tree)
        fail (x->pos, "a `%s` cannot be a constant", typetext (i->type));

    i->blob = compute (x->c, i->type, &e);
    i->state = 2;
    untrap (&trap);

    return i->blob;
}

/* Check the signature that an impl gives for each function of its trait.  */
static void
checkimpl (decl_t d)
{
    const tree_t *n = N (D (d)->impl);
    env_t outer = { .mod = D (d)->mod, .feats = D (d)->feats };
    sym_t rest;
    decl_t trait = n->b ? pathof (n->b, &outer, &rest, NULL) : 0;

    if (!trait)
        return;

    node_t want = 0;

    each (x, N (D (trait)->node)->c) if (N (x)->a == D (d)->name) want = x;

    if (!want)
        fail (pos_ (D (d)->node), "the trait `%s` has no function `%s`",
              declpath (trait), textof (D (d)->name));

    if (countof (D (d)->generics))
        return;

    env_t mine = envof (d, 0, 0);
    env_t other
        = { .mod = D (trait)->mod, .self = mine.self, .feats = D (d)->feats };
    const tree_t *a = N (D (d)->node), *b = N (want);
    bool good = countof (a->c) == countof (b->c)
                && !itemof (a->d, 0) == !itemof (b->d, 0);

    if (good)
        each (x, a->c) good &= resolve (N (x)->b, &mine)
                               == resolve (N (itemof (b->c, i_x))->b, &other);

    if (good && itemof (a->d, 0))
        good = resolve (itemof (a->d, 0), &mine)
               == resolve (itemof (b->d, 0), &other);

    if (!good)
        fail (a->pos, "`%s` has other types than in the trait `%s`",
              textof (D (d)->name), declpath (trait));
}

void
checkdecl (decl_t d)
{
    declinfo_t *i = D (d);
    env_t e = { .mod = i->mod, .feats = i->feats };

    here = pos_ (i->node);

    switch (i->kind)
    {
    case n_struct:
    case n_enum:
        if (!countof (i->generics))
            layout (typenamed (i->kind == n_struct ? t_struct : t_enum, d, 0));

        each (a, i->attrs) if (!strcmp (textof (N (a)->a), "derive"))
            each (x, N (a)->b) if (strcmp (textof (N (x)->a), "Copy")) fail (
                pos_ (x), "`%s` cannot be derived yet", textof (N (x)->a));
        break;

    case n_type:
        if (!countof (i->generics))
            resolve (addnode (n_name, 0, N (i->node)->pos, i->name, 0, 0, 0),
                     &e);
        break;

    case n_const:
    case n_static:
        valueof (d);
        break;

    case n_use:
        lookup (i->mod, i->name);
        break;

    case n_fn:
        if (i->impl)
            checkimpl (d);

        if (!countof (i->generics))
            ensure (instof (d, 0, 0), st_done);
        break;
    }
}
