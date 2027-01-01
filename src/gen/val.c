/* val.c - Values, places and references.

   Part of the Melo project, under the MIT License.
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

void
addparam (type_t t)
{
    uint32_t l = addlocal (M, t, 0, 0);

    M->locals.at[l].isparam = true;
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

val_t
constantof (uint8_t kind, uint32_t a, type_t t)
{
    return (val_t){ addconst (M,
                              (constant_t){
                                  .type = t, .kind = kind, .bits = a, .a = a }),
                    t };
}

bool
isbelow (val_t v, uint64_t end)
{
    const constant_t *c = M->constants.at + indexof (v.o);

    return kindof (v.o) == v_const && c->kind == c_bits && c->bits < end;
}

val_t
opennumber (type_t t, uwide_t bits, uint32_t pos)
{
    return (val_t){
        addconst (M, (constant_t){ .type = t, .bits = bits, .a = pos }), t
    };
}

uint32_t
deref (uint32_t place)
{
    return stepto (place, p_deref, 0, T (baseof (placetype (place)))->of);
}

uint32_t
namedby (uint32_t l)
{
    return M->locals.at[l].isalias ? deref (placeof (l)) : placeof (l);
}

val_t
refto (uint32_t place, bool ismut, uint32_t pos)
{
    type_t t = typeref (placetype (place), ismut);
    bool isbehind = false, ispacked = false;

    eachstep (x, M, place)
    {
        bool isderef = x.step.kind == p_deref;

        isbehind |= isderef;
        ispacked = !isderef && (ispacked || x.on->ispacked);
    }

    if (ispacked && layout (placetype (place))->align > 1)
        fail (pos, "a part of a packed struct may have any address, so it can "
                   "only be copied");

    if (!isbehind)
        M->locals.at[M->places.at[place].local].isborrowed = true;

    return moved (
        give ((stmt_t){ .kind = s_ref, .op = ismut, .place = place }, t, pos));
}

val_t
borrow (uint32_t place, bool ismut, uint32_t pos)
{
    if (ismut)
    {
        needsmut (place, pos);
        guard (place, true, pos);
    }

    return refto (place, ismut, pos);
}

/* Let PLACE be moved out of the local that it is a part of, or fail.  */
static void
splits (uint32_t place, uint32_t pos)
{
    if (M->locals.at[M->places.at[place].local].isapart)
        return;

    eachstep (x, M, place)
    {
        if (x.step.kind != p_field)
            fail (pos,
                  "a `%s` cannot be moved out of what contains it; take it "
                  "apart with a pattern, or borrow it",
                  typetext (placetype (place)));

        if (layout (baseof (x.t))->isown)
            fail (pos,
                  "a `%s` cannot be taken apart, as it has a function "
                  "`drop`",
                  typetext (x.t));
    }

    M->issplit = true;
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
        return borrow (deref (again (place)), true, pos);

    if (M->places.at[place].n)
        splits (place, pos);

    return (val_t){ opnd (v_move, place), t };
}

val_t
taken (uint32_t place)
{
    type_t t = placetype (place);
    uint8_t kind = layout (t)->iscopy ? v_copy : v_move;

    return (val_t){ isempty (t) ? 0 : opnd (kind, place), t };
}

/* Let the last statement write to PLACE, and not to a temporary local, if V is
   what it gave.  Return whether this is possible.  */
static bool
writesto (uint32_t place, val_t v)
{
    const block_t *b = M->blocks.at + g->cur;
    uint32_t from = indexof (v.o);

    if (kindof (v.o) == v_const || !b->stmts.n)
        return false;

    stmt_t *s = b->stmts.at + b->stmts.n - 1;

    /* The place that `give` returns is the next one after that it writes to.
       Any other may be of a local that has a name for a condition.  */
    if (!s->dst || from != s->dst + 1 || !istemp (from)
        || M->places.at[s->dst].local != M->places.at[from].local)
        return false;

    const place_t *to = M->places.at + place;
    const local_t *l = M->locals.at + to->local;
    type_t t = placetype (place);
    uint8_t kind = T (t)->kind;

    /* A larger value can be made of what is in the variable before, and what
       has a reference to it is wrong where it changes.  */
    if (to->n || t != placetype (from) || l->isborrowed
        || (l->name && kind != t_int && kind != t_float && kind != t_bool))
        return false;

    /* Nothing is left there that would have to be dropped.  */
    M->locals.at[M->places.at[from].local].type = ty_unit;
    s->dst = place;

    return true;
}

void
storeto (uint32_t place, val_t v, uint32_t pos)
{
    if (isempty (v.t) || !v.o || writesto (place, v))
        return;

    add ((stmt_t){ .kind = s_use, .dst = place, .a = v.o }, pos);
}

val_t
give (stmt_t s, type_t t, uint32_t pos)
{
    uint32_t l = temp (t, pos);

    s.dst = placeof (l);
    add (s, pos);

    return copyof (l);
}

void
add (stmt_t s, uint32_t pos)
{
    stmt_t *new = put (s.kind, pos);

    s.pos = new->pos;
    *new = s;
}

uint32_t
addcall (stmt_t s, type_t t, uint32_t pos)
{
    uint32_t l = isempty (t) ? 0 : temp (t, pos);

    s.dst = l ? placeof (l) : 0;
    add (s, pos);

    if (t == ty_never)
        stop (e_stop);

    return l;
}

val_t
readtagof (uint32_t place, type_t t, uint32_t pos)
{
    return give ((stmt_t){ .kind = s_tag, .place = place }, tagof (t), pos);
}

val_t
isvariant (val_t tag, type_t t, uint32_t v, uint32_t pos)
{
    val_t want = number (tag.t, itemof (T (t)->numbers, v));

    return operate (o_eq, tag, want, ty_bool, pos);
}

uint32_t
operands (const val_t *v, uint32_t count)
{
    uint32_t list = M->lists.n;

    push (&M->lists, count);

    for (uint32_t i = 0; i < count; i++)
        push (&M->lists, v[i].o);

    return list;
}

uint32_t
early (const node_t *at, uint32_t count)
{
    while (count && isquiet (at[count - 1]))
        count--;

    return count ? count - 1 : 0;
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

uint32_t
inplace (val_t v, uint32_t pos)
{
    return placeof (keep (v, pos));
}

val_t
copyof (uint32_t l)
{
    return (val_t){ opnd (v_copy, placeof (l)), M->locals.at[l].type };
}

uint32_t
apart (uint32_t place, uint32_t pos)
{
    uint32_t l = keep (loadfrom (place, pos), pos);

    M->locals.at[l].isapart = true;

    return placeof (l);
}

/* Return whether the local that is all of PLACE has the same number as long as
   it lives.  */
static bool
isfixed (uint32_t place)
{
    const place_t *p = M->places.at + place;
    const local_t *l = M->locals.at + p->local;

    return !p->n && !l->ismut && !l->islate && isscalar (l->type);
}

val_t
hold (val_t v, uint32_t pos)
{
    if (kindof (v.o) == v_const || istemp (indexof (v.o))
        || isfixed (indexof (v.o)))
        return v;

    uint32_t l = keep (v, pos);

    return taken (placeof (l));
}

val_t
holdfar (val_t v, uint32_t pos)
{
    const place_t *p = M->places.at + indexof (v.o);
    bool isfar = false;

    if (kindof (v.o) != v_copy)
        return v;

    for (uint32_t i = 0; i < p->n; i++)
        isfar |= M->projs.at[p->first + i].kind == p_deref;

    return isfar ? hold (v, pos) : v;
}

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

bool
isopen (node_t n)
{
    const tree_t *x = N (n);

    if (x->kind == n_un && x->op == o_neg)
        return isopen (x->a);

    return (x->kind == n_int || x->kind == n_float) && !x->b;
}
