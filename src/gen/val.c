/* val.c - Values, places and references.

   Part of the LEM project, under the MIT License.
   SPDX-License-Identifier: MIT

   Types flow down as what is wanted, and up as what is there.  The type of each
   name is known where it is declared, so there is nothing to solve later.
   Functions with <> are checked for each set of types that they are used with.

   Everything that could go wrong at run time becomes a check here, and prove.c
   removes those that cannot fail.  */

#include "gen/gen.h"

struct gen *g;

__typeof__ (blobs) blobs;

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
bool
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
val_t
opennumber (type_t t, uwide_t bits, uint32_t pos)
{
    return (val_t){
        addconst (M, (constant_t){ .type = t, .bits = bits, .a = pos }), t
    };
}

/* Return PLACE behind the reference that it has.  */
uint32_t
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

    type_t at = M->locals.at[p->local].type;
    bool ispacked = false;

    for (uint32_t i = 0; i < p->n; i++)
    {
        proj_t x = M->projs.at[p->first + i];

        isbehind |= x.kind == p_deref;
        ispacked = x.kind != p_deref && (ispacked || T (baseof (at))->ispacked);
        at = steptype (at, x);
    }

    if (ispacked && layout (placetype (place))->align > 1)
        fail (pos, "a part of a packed struct may have any address, so it can "
                   "only be copied");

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

    if (isunsized (T (base)->kind))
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
val_t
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
bool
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
bool
isopen (node_t n)
{
    const tree_t *x = N (n);

    if (x->kind == n_un && x->op == o_neg)
        return isopen (x->a);

    return (x->kind == n_int || x->kind == n_float) && !x->b;
}
