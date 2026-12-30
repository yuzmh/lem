/* match.c - Patterns.

   Part of the LEM project, under the MIT License.
   SPDX-License-Identifier: MIT

   A pattern is a name, a value, or one way to make its type, with patterns for
   the parts.  All questions about patterns begin with `look`, which tells which
   of these it is.  A pattern for a value also fits a reference to it, and its
   names are references then.  */

#include "gen/gen.h"
#include <string.h>

enum shape
{
    a_all,   /* It fits everything: a name, or _.  */
    a_ref,   /* It is for what the reference points to.  */
    a_make,  /* Variant I of an enum, a struct or a tuple.  */
    a_value, /* A number, a range of them, or a constant.  */
    a_some   /* One of several.  */
};

struct look
{
    uint8_t shape;
    int variant;   /* -1 for a struct or a tuple.  */
    type_t parts;  /* The type that has the parts.  */
    uint32_t n;    /* The number of parts.  */
    node_t *inner; /* Their patterns, or 0 for those left out.  */
    list_t types;
};

/* Return what the pattern N is for a T, or fail if it cannot be one.  */
static struct look
look (node_t n, type_t t)
{
    struct look l = { .variant = -1 };
    const tree_t *x = N (n);
    const typeinfo_t *y = T (baseof (t));
    int variant = -1;

    if (!n || x->kind == n_any)
        return l;

    if (x->kind == n_alt)
        return l.shape = a_some, l;

    if (x->kind == n_bind)
    {
        type_t inner = baseof (t);

        while (T (inner)->kind == t_ref)
            inner = baseof (T (inner)->of);

        sym_t rest;
        decl_t d = x->op ? 0 : pathof (n, &g->env, &rest, NULL);
        bool isconst = d && D (d)->kind == n_const;

        /* A name alone is a variant or a constant if there is one.  */
        if (x->op || (variantof (n, inner) < 0 && !isconst))
            return l;
    }

    if (y->kind == t_ref)
        return l.shape = a_ref, l;

    t = baseof (t);
    y = layout (t);
    l.shape = a_make;
    l.parts = t;

    node_t path = x->kind == n_bind ? n : x->a;

    switch (x->kind)
    {
    case n_tuple:
        if (y->kind != t_tuple || countof (y->args) != countof (x->a))
            fail (x->pos, "this pattern does not fit a `%s`", typetext (t));

        l.types = y->args;
        break;

    case n_bind:
    case n_part:
    case n_fields:
        if (y->kind == t_enum)
        {
            variant = variantof (path, t);

            if (variant < 0)
                fail (x->pos, "`%s` has no such variant", typetext (t));

            l.variant = variant;
            l.parts = itemof (y->fields, variant);
            l.types = T (l.parts)->args;
        }
        else if (y->kind == t_struct && x->kind != n_bind)
        {
            sym_t rest;
            decl_t d = pathof (path, &g->env, &rest, NULL);

            if (!strcmp (textof (N (path)->a), "Self") && g->env.self)
                d = T (baseof (g->env.self))->decl;

            if (d != y->decl)
                fail (x->pos, "this pattern does not fit a `%s`", typetext (t));

            l.types = y->fields;
        }
        else if (x->kind == n_bind)
            return l.shape = a_value, l;
        else
            fail (x->pos, "this pattern does not fit a `%s`", typetext (t));
        break;

    default:
        return l.shape = a_value, l;
    }

    l.n = countof (l.types);
    l.inner = take ((l.n + 1) * sizeof *l.inner);

    if (x->kind == n_fields)
    {
        const tree_t *of = N (D (y->decl)->node);
        list_t names = variant < 0 ? of->c : N (itemof (of->c, variant))->b;

        each (f, x->b)
        {
            uint32_t i = 0;

            while (i < l.n && N (itemof (names, i))->a != N (f)->a)
                i++;

            if (i == l.n)
                fail (N (f)->pos, "there is no field `%s`", textof (N (f)->a));

            if (variant < 0 && !N (itemof (names, i))->op
                && !sees (g->env.mod, D (y->decl)->mod))
                fail (N (f)->pos, "the field `%s` is private",
                      textof (N (f)->a));

            l.inner[i] = N (f)->b;
        }

        if (countof (x->b) < l.n && !x->op)
            fail (x->pos, "some fields are missing; end with `..` to leave "
                          "them out");
    }
    else
    {
        list_t from = x->kind == n_tuple ? x->a : x->kind == n_part ? x->b : 0;

        if (countof (from) != l.n)
            fail (x->pos, "there are %u values here, and not %u", l.n,
                  countof (from));

        each (f, from)
            l.inner[i_f] = f;
    }

    return l;
}

/* Return the part I of PLACE.  */
static uint32_t
part (const struct look *l, uint32_t place, uint32_t i)
{
    if (l->variant >= 0)
        place = stepto (place, p_variant, l->variant, l->parts);

    return stepto (place, p_field, i, itemof (l->types, i));
}

/* Return PLACE behind its reference.  */
static uint32_t
behind (uint32_t place)
{
    return stepto (place, p_deref, 0, T (baseof (placetype (place)))->of);
}

/* Go to NO unless V holds.  */
void
only (val_t v, uint32_t no)
{
    uint32_t yes = addblock (g->m);

    branch (v, yes, no);
    g->cur = yes;
}

/* Return whether A and B are the same place.  */
static bool
issame (uint32_t a, uint32_t b)
{
    const place_t *x = M->places.at + a, *y = M->places.at + b;

    if (x->local != y->local || x->n != y->n)
        return false;

    for (uint32_t i = 0; i < x->n; i++)
    {
        const proj_t *p = M->projs.at + x->first + i;
        const proj_t *q = M->projs.at + y->first + i;

        if (p->kind != q->kind || p->a != q->a)
            return false;
    }

    return true;
}

/* Return a local with the tag of the enum in PLACE.  All arms of a `match` ask
   for that of its value, which is read once.  */
static uint32_t
tagin (uint32_t place, uint32_t pos)
{
    if (g->tag && issame (g->tagof, place))
        return g->tag;

    uint32_t tag = temp (tagof (baseof (placetype (place))), pos);
    uint32_t dst = placeof (tag), from = again (place);
    stmt_t *s = put (s_tag, pos);

    s->dst = dst;
    s->place = from;

    /* What is read here is there in all arms.  */
    if (g->start == g->cur && !g->tag)
    {
        g->tag = tag;
        g->tagof = from;
    }

    return tag;
}

void
test (node_t n, uint32_t place, uint32_t no)
{
    type_t t = placetype (place);
    struct look l = look (n, t);
    const tree_t *x = N (n);

    switch (l.shape)
    {
    case a_ref:
        test (n, behind (place), no);
        break;

    case a_make:
        if (l.variant >= 0)
        {
            const typeinfo_t *y = T (baseof (t));
            uint32_t tag = tagin (place, x->pos);
            type_t of = tagof (baseof (t));
            val_t is = { opnd (v_copy, placeof (tag)), of };

            if (countof (y->fields) > 1)
                only (binary (o_eq, is,
                              number (of, itemof (y->numbers, l.variant)),
                              x->pos),
                      no);
        }

        for (uint32_t i = 0; i < l.n; i++)
            if (l.inner[i])
                test (l.inner[i], part (&l, place, i), no);
        break;

    case a_value:
    {
        val_t v = loadfrom (again (place), x->pos);
        type_t of = baseof (t);

        if (x->kind == n_range)
        {
            only (binary (o_ge, v, exprto (x->a, of), x->pos), no);
            v = loadfrom (again (place), x->pos);
            only (binary (x->op ? o_le : o_lt, v, exprto (x->b, of), x->pos),
                  no);
        }
        else if (x->kind == n_bind)
        {
            node_t name = addnode (n_name, 0, x->pos, x->a, 0, 0, 0);

            N (name)->mark = x->mark;
            only (binary (o_eq, v, exprto (name, of), x->pos), no);
        }
        else
            only (binary (o_eq, v, exprto (n, of), x->pos), no);
        break;
    }

    case a_some:
    {
        uint32_t yes = addblock (g->m);

        each (y, x->a)
        {
            bool islast = i_y + 1 == countof (x->a);
            uint32_t next = islast ? no : addblock (g->m);

            test (y, again (place), next);
            jump (yes);

            if (!islast)
                g->cur = next;
        }

        g->cur = yes;
        break;
    }
    }
}

/* Return whether N has names.  */
static bool
hasnames (node_t n, type_t t)
{
    struct look l = look (n, t);

    if (l.shape == a_all)
        return n && N (n)->kind == n_bind;

    if (l.shape == a_ref)
        return hasnames (n, T (baseof (t))->of);

    if (l.shape == a_make)
        for (uint32_t i = 0; i < l.n; i++)
            if (hasnames (l.inner[i], itemof (l.types, i)))
                return true;

    if (l.shape == a_some)
        each (x, N (n)->a)
            if (hasnames (x, t))
                return true;

    return false;
}

/* Set the names in N.  MODE is 1 behind a reference, and 2 behind one with
   `mut`.  */
static void
bindto (node_t n, uint32_t place, bool ismoved, int mode)
{
    type_t t = placetype (place);
    struct look l = look (n, t);
    const tree_t *x = N (n);

    switch (l.shape)
    {
    case a_all:
        if (n && x->kind == n_bind)
        {
            val_t v;

            if (mode == 2)
                guard (place, true, x->pos);

            if (mode)
                v = refto (place, mode == 2, x->pos);
            else if (t == ty_unit)
                v = (val_t){ 0, t };
            else
                v = (val_t){ opnd (layout (t)->iscopy ? v_copy : v_move, place),
                             t };

            uint32_t to = temp (v.t, x->pos);

            storeto (placeof (to), v, x->pos);
            g->m->locals.at[to].name = x->a;
            g->m->locals.at[to].ismut = x->op;
            bindname (x->a, x->mark, to);
        }
        else if (ismoved && layout (t)->isdrop)
            put (s_drop, n ? x->pos : 0)->place = place;
        break;

    case a_ref:
    {
        int next = T (baseof (t))->ismut && mode != 1 ? 2 : 1;

        bindto (n, behind (place), false, next);
        break;
    }

    case a_make:
        if (ismoved && layout (baseof (t))->isown)
            fail (x->pos,
                  "a `%s` cannot be taken apart, as it has a function "
                  "`drop`",
                  typetext (t));

        for (uint32_t i = 0; i < l.n; i++)
            bindto (l.inner[i], part (&l, again (place), i), ismoved, mode);
        break;

    case a_some:
        if (hasnames (n, t))
            fail (x->pos, "there are no names in a pattern with `|`");

        if (ismoved && layout (t)->isdrop)
            put (s_drop, x->pos)->place = place;
        break;
    }
}

void
bindall (node_t n, uint32_t place, bool ismoved)
{
    bindto (n, place, ismoved, 0);
}

bool
ismoving (node_t n, type_t t)
{
    struct look l = look (n, t);

    if (l.shape == a_all)
        return n && N (n)->kind == n_bind && !layout (t)->iscopy;

    if (l.shape == a_make)
        for (uint32_t i = 0; i < l.n; i++)
            if (ismoving (l.inner[i], itemof (l.types, i)))
                return true;

    return false;
}

/* Rows of patterns, for values of several types at once.  */
struct rows
{
    nums_t cells;
    uint32_t n, width;
};

/* Add the ROW without its first pattern, but with the parts of it before the
   others.  */
static void
addrow (struct rows *to, const node_t *inner, uint32_t n, const node_t *row,
        uint32_t width)
{
    for (uint32_t i = 0; i < n; i++)
        push (&to->cells, inner ? inner[i] : 0);

    for (uint32_t i = 1; i < width; i++)
        push (&to->cells, row[i]);

    to->n++;
}

static bool covers (const struct rows *r, const type_t *of);

/* Return whether the rows of R that fit variant I of a T, whose parts have the
   types in PARTS, cover everything.  */
static bool
coverspart (const struct rows *r, const type_t *of, type_t t, int i,
            list_t parts)
{
    uint32_t n = countof (parts), width = n + r->width - 1;
    struct rows next = { .width = width };
    type_t inner[width + 1];

    for (uint32_t k = 0; k < n; k++)
        inner[k] = itemof (parts, k);

    for (uint32_t k = 1; k < r->width; k++)
        inner[n + k - 1] = of[k];

    for (uint32_t k = 0; k < r->n; k++)
    {
        const node_t *row = r->cells.at + (size_t)k * r->width;
        struct look l = look (row[0], t);

        if (l.shape == a_all)
            addrow (&next, NULL, n, row, r->width);
        else if (l.shape == a_make && l.variant == i)
            addrow (&next, l.inner, n, row, r->width);
        else if (l.shape == a_value && N (row[0])->kind == n_bool
                 && (int)N (row[0])->a == i)
            addrow (&next, NULL, 0, row, r->width);
    }

    bool good = covers (&next, inner);

    vecdrop (&next.cells);

    return good;
}

/* Return whether each value fits one of the rows.  */
static bool
covers (const struct rows *r, const type_t *of)
{
    if (!r->width)
        return r->n;

    /* Several patterns in one are several rows.  */
    struct rows flat = { .width = r->width };
    type_t t = baseof (of[0]);
    bool isref = false, ismade = false, isbool = false, good;

    for (uint32_t k = 0; k < r->n; k++)
    {
        const node_t *row = r->cells.at + (size_t)k * r->width;
        struct look l = look (row[0], t);

        if (l.shape == a_some)
            each (x, N (row[0])->a)
            {
                addrow (&flat, &x, 1, row, r->width);
                isref |= look (x, t).shape == a_ref;
            }
        else
            addrow (&flat, row, 1, row, r->width);
    }

    for (uint32_t k = 0; k < flat.n; k++)
    {
        node_t n = flat.cells.at[(size_t)k * r->width];
        struct look l = look (n, t);

        isref |= l.shape == a_ref;
        ismade |= l.shape == a_make;
        isbool |= l.shape == a_value && N (n)->kind == n_bool;
    }

    if (isref)
    {
        type_t inner[r->width];

        memcpy (inner, of, sizeof inner);
        inner[0] = T (t)->of;
        good = covers (&flat, inner);
    }
    else if (ismade && T (t)->kind == t_enum)
    {
        good = true;

        for (uint32_t i = 0; good && i < countof (layout (t)->fields); i++)
            good = coverspart (&flat, of, t, i,
                               T (itemof (T (t)->fields, i))->args);
    }
    else if (ismade)
        good = coverspart (&flat, of, t, -1,
                           T (t)->kind == t_tuple ? T (t)->args
                                                  : layout (t)->fields);
    else if (isbool)
        good = coverspart (&flat, of, t, 0, 0)
               && coverspart (&flat, of, t, 1, 0);
    else
        /* Only rows for all numbers are sure to fit.  */
        good = coverspart (&flat, of, t, -2, 0);

    vecdrop (&flat.cells);

    return good;
}

bool
iscertain (node_t n, type_t t)
{
    struct rows r = { .width = 1, .n = 1 };

    push (&r.cells, n);

    bool good = covers (&r, &t);

    vecdrop (&r.cells);

    return good;
}

val_t
match (node_t n, type_t want)
{
    const tree_t *x = N (n);
    mir_t *m = g->m;
    uint32_t end = addblock (m), l = 0;
    struct rows r = { .width = 1 };
    type_t t = want;

    enter ();

    uint32_t p = place (x->a);
    type_t of = placetype (p);
    uint32_t tag = 0, tagat = 0, first = g->cur;

    each (arm, x->b)
    {
        const tree_t *y = N (arm);
        uint32_t next = addblock (m), from = again (p);

        enter ();
        g->tag = tag;
        g->tagof = tagat;
        g->start = i_arm ? 0 : first;
        test (y->a, again (p), next);
        tag = g->tag;
        tagat = g->tagof;
        g->tag = g->start = 0;

        bool ismoved = ismoving (y->a, of);

        if (ismoved)
        {
            if (y->b)
                fail (y->pos, "an arm with a condition cannot move the value; "
                              "match on a reference");

            /* The arm owns the value, and takes it apart.  */
            uint32_t whole = addlocal (m, of, 0, y->pos);
            val_t v = loadfrom (again (p), y->pos);

            storeto (placeof (whole), v, y->pos);
            m->locals.at[whole].isapart = true;
            from = placeof (whole);
        }

        bindall (y->a, from, ismoved);

        if (y->b)
        {
            uint32_t yes = addblock (m);

            /* A condition may change the value.  */
            tag = 0;

            cond (y->b, yes, next);
            g->cur = yes;
        }
        else
        {
            push (&r.cells, y->a);
            r.n++;
        }

        val_t v = expr (y->c, t);

        if (v.t != ty_never)
        {
            if (!t || t == ty_never)
                t = v.t;

            v = coerce (v, t, N (y->c)->pos);

            if (!l && t != ty_unit)
                l = addlocal (m, t, 0, x->pos);

            if (l)
                storeto (placeof (l), v, N (y->c)->pos);
        }

        quit (y->pos);
        jump (end);
        g->cur = next;
    }

    if (!covers (&r, &of))
        fail (x->pos, "this does not cover all values of `%s`", typetext (of));

    vecdrop (&r.cells);
    m->blocks.at[g->cur].end = e_stop;
    g->cur = end;
    quit (x->pos);

    if (!l)
        return (val_t){ 0, t ? t : ty_never };

    push (&g->owned, l);

    return loadfrom (placeof (l), x->pos);
}
