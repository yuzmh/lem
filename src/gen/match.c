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
    a_list,  /* Some elements of an array or a slice.  */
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
    int rest;             /* Of a list: how many are before the `..`, or -1.  */
    node_t pattern, name; /* The list, and the name of its rest.  */
};

/* Return the pattern in N, which can give all of its value a name, too.  */
static node_t
unnamed (node_t n)
{
    while (n && N (n)->kind == n_bind && N (n)->b)
        n = N (n)->b;

    return n;
}

/* Set L to the elements of a T that the list N is for.  */
static void
looklist (struct look *l, node_t n, type_t t)
{
    const typeinfo_t *y = T (t);
    list_t all = N (n)->a;
    uint32_t count = countof (all), types_[count + 1];

    if (y->kind != t_array && y->kind != t_slice)
        fail (pos_ (n), "this pattern does not fit a `%s`", typetext (t));

    l->shape = a_list;
    l->rest = -1;
    l->pattern = n;
    l->inner = take ((count + 1) * sizeof *l->inner);

    each (x, all)
    {
        const tree_t *e = N (unnamed (x));

        if (e->kind != n_any || !e->op)
        {
            types_[l->n] = y->of;
            l->inner[l->n++] = x;
            continue;
        }

        if (l->rest >= 0)
            fail (e->pos, "there is one `..` in a list at most");

        l->rest = i_x;
        l->name = N (x)->kind == n_bind ? x : 0;
    }

    l->types = listof (types_, l->n);

    if (y->kind == t_array
        && (l->rest < 0 ? l->n != y->value : l->n > y->value))
        fail (pos_ (n), "this pattern does not fit a `%s`", typetext (t));
}

/* Return what the pattern N is for a T, or fail if it cannot be one.  */
static struct look
look (node_t n, type_t t)
{
    struct look l = { .variant = -1 };

    n = unnamed (n);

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
    case n_array:
        looklist (&l, n, t);

        return l;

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
        else if (x->kind == n_bind || (x->kind == n_part && !x->b))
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

/* Return a local with the index of part I of the list in PLACE.  Those behind
   the `..` count from its end.  */
static uint32_t
indexin (const struct look *l, uint32_t place, uint32_t i)
{
    uint32_t pos = pos_ (l->pattern);
    val_t at = number (ty_usize, i);

    if (l->rest >= 0 && i >= (uint32_t)l->rest)
        at = operate (o_sub, lengthof (place, pos), number (ty_usize, l->n - i),
                      ty_usize, pos);

    uint32_t to = keep (at, pos);

    M->locals.at[to].list = l->pattern;

    return to;
}

/* Return the part I of PLACE.  */
static uint32_t
part (const struct look *l, uint32_t place, uint32_t i)
{
    if (l->shape == a_list)
        return stepto (place, p_index, indexin (l, place, i),
                       itemof (l->types, i));

    if (l->variant >= 0)
        place = stepto (place, p_variant, l->variant, l->parts);

    return stepto (place, p_field, i, itemof (l->types, i));
}

/* Go to NO unless V holds.  */
static void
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

    uint32_t from = again (place);
    val_t v = readtagof (from, baseof (placetype (place)), pos);
    uint32_t tag = M->places.at[indexof (v.o)].local;

    /* What is read here is there in all arms.  */
    if (g->start == g->cur && !g->tag)
    {
        g->tag = tag;
        g->tagof = from;
    }

    return tag;
}

/* Set AT to the number that the pattern N is, or return false.  */
static bool
isnumber (node_t n, wide_t *at)
{
    const tree_t *x = N (n);
    bool isneg = x->kind == n_un;

    x = isneg ? N (x->a) : x;

    if (x->kind != n_int || ints.at[x->a] >> 64)
        return false;

    *at = isneg ? -(wide_t)ints.at[x->a] : (wide_t)ints.at[x->a];

    return true;
}

/* Set LOW and HIGH to the first and the last T that fit the pattern N, or
   return false if this is not known here.  */
static bool
span (node_t n, type_t t, wide_t *low, wide_t *high)
{
    const tree_t *x = N (n);

    if (x->kind != n_range)
        return isnumber (n, low) && (*high = *low, true);

    *low = typemin (t);
    *high = typemax (t);

    if ((x->a && !isnumber (x->a, low)) || (x->b && !isnumber (x->b, high)))
        return false;

    *high -= x->b && !x->op;

    if (*low > *high)
        fail (x->pos, "nothing is in this range");

    return true;
}

void
test (node_t n, uint32_t place, uint32_t no)
{
    type_t t = placetype (place);
    struct look l = look (n, t);

    n = unnamed (n);

    const tree_t *x = N (n);

    switch (l.shape)
    {
    case a_ref:
        test (n, deref (place), no);
        break;

    case a_list:
        if (T (baseof (t))->kind == t_slice && (l.n || l.rest < 0))
            only (operate (l.rest < 0 ? o_eq : o_ge,
                           lengthof (again (place), x->pos),
                           number (ty_usize, l.n), ty_bool, x->pos),
                  no);

        for (uint32_t i = 0; i < l.n; i++)
            if (look (l.inner[i], itemof (l.types, i)).shape != a_all)
                test (l.inner[i], part (&l, again (place), i), no);
        break;

    case a_make:
        if (l.variant >= 0)
        {
            type_t of = baseof (t);
            uint32_t tag = tagin (place, x->pos);
            val_t is = { opnd (v_copy, placeof (tag)), tagof (of) };

            if (countof (T (of)->fields) > 1)
                only (isvariant (is, of, l.variant, x->pos), no);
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
            wide_t low, high;

            /* This looks whether anything is in it.  */
            span (n, of, &low, &high);

            if (x->a)
                only (binary (o_ge, v, exprto (x->a, of), x->pos), no);

            v = loadfrom (again (place), x->pos);

            if (x->b)
                only (
                    binary (x->op ? o_le : o_lt, v, exprto (x->b, of), x->pos),
                    no);
        }
        else if (x->kind == n_part)
            only (binary (o_eq, v, exprto (x->a, of), x->pos), no);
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

/* Return whether N has names, or with ISMOVING, one that takes a value which
   cannot be copied out of a T.  */
static bool
names (node_t n, type_t t, bool ismoving)
{
    bool isname = n && N (n)->kind == n_bind;

    if (isname && N (n)->b)
        return !ismoving || !layout (t)->iscopy;

    struct look l = look (n, t);

    if (l.shape == a_all)
        return isname && (!ismoving || !layout (t)->iscopy);

    if (l.shape == a_ref)
        return !ismoving && names (n, T (baseof (t))->of, false);

    if (l.name && !ismoving)
        return true;

    if (l.shape == a_make || l.shape == a_list)
        for (uint32_t i = 0; i < l.n; i++)
            if (names (l.inner[i], itemof (l.types, i), ismoving))
                return true;

    if (l.shape == a_some)
        each (x, N (n)->a)
            if (names (x, t, ismoving))
                return true;

    return false;
}

bool
ismoving (node_t n, type_t t)
{
    return names (n, t, true);
}

/* How the names of a pattern get their values.  */
enum
{
    m_take,
    m_ref,  /* As references, behind one.  */
    m_mut,  /* The same with `mut`.  */
    m_alias /* They stand for the place itself, which nothing takes yet.  */
};

/* Give the name in N to the local L.  */
static void
nameone (node_t n, uint32_t l)
{
    const tree_t *x = N (n);

    M->locals.at[l].name = x->a;
    M->locals.at[l].ismut = x->op;
    bindname (x->a, x->mark, l);
}

/* Let the name in N stand for the value in PLACE, or for a reference to it as
   MODE says.  */
static void
bindone (node_t n, uint32_t place, int mode)
{
    type_t t = placetype (place);
    const tree_t *x = N (n);
    val_t v;

    if (mode == m_alias && layout (t)->iscopy)
        mode = m_take;

    if (mode == m_mut)
        guard (place, true, x->pos);

    if (mode)
        v = refto (place, mode == m_mut, x->pos);
    else if (t == ty_unit)
        v = (val_t){ 0, t };
    else
        v = (val_t){ opnd (layout (t)->iscopy ? v_copy : v_move, place), t };

    uint32_t to = temp (v.t, x->pos);

    storeto (placeof (to), v, x->pos);
    nameone (n, to);
    M->locals.at[to].isalias = mode == m_alias;
}

/* Return an array of the N elements of the one in PLACE from FIRST on.  */
static val_t
restof (uint32_t place, uint64_t first, uint64_t n, uint32_t pos)
{
    type_t of = T (baseof (placetype (place)))->of, t = typearray (of, n);
    uint8_t kind = layout (of)->iscopy ? v_copy : v_move;

    if (!layout (t)->size)
        return make (t, 0, NULL, 0, pos);

    val_t all = give ((stmt_t){ .kind = s_fill, .op = 1 }, t, pos);
    struct count c = countfrom (0, n, pos);
    val_t now = { opnd (v_copy, placeof (c.at)), ty_usize };
    uint32_t from = keep (
        operate (o_add, now, number (ty_usize, first), ty_usize, pos), pos);

    storeto (stepto (again (indexof (all.o)), p_index, c.at, of),
             (val_t){ opnd (kind, stepto (place, p_index, from, of)), of },
             pos);
    countnext (c, pos);

    return loadfrom (indexof (all.o), pos);
}

/* Let the name of the rest of the list L in PLACE stand for a slice, or for an
   array if this is taken.  */
static void
bindrest (const struct look *l, uint32_t place, int mode)
{
    const tree_t *x = N (l->name);
    type_t of = T (baseof (placetype (place)))->of;

    if (!mode)
    {
        uint64_t n = T (baseof (placetype (place)))->value - l->n;
        uint32_t to = temp (typearray (of, n), x->pos);

        storeto (placeof (to), restof (place, l->rest, n, x->pos), x->pos);
        nameone (l->name, to);
        return;
    }

    if (mode == m_mut)
        guard (place, true, x->pos);

    uint32_t first = keep (number (ty_usize, l->rest), x->pos);
    val_t len = operate (o_sub, lengthof (again (place), x->pos),
                         number (ty_usize, l->n), ty_usize, x->pos);

    M->locals.at[first].list = l->pattern;
    place = stepto (again (place), p_index, first, of);

    val_t v[] = { refto (place, mode == m_mut, x->pos), len };

    v[1] = hold (len, x->pos);

    uint32_t to
        = keep (make (typeref (typeslice (of), mode == m_mut), 0, v, 2, x->pos),
                x->pos);

    nameone (l->name, to);
}

static void bindto (node_t n, uint32_t place, bool ismoved, int mode);

/* Set the names of the pattern N that fits, one of several, which all have the
   same ones.  */
static void
bindsome (node_t n, uint32_t place, bool ismoved, int mode)
{
    const tree_t *x = N (n);
    uint32_t end = addblock (M), first = g->vars.n, last = first;

    each (y, x->a)
    {
        bool islast = i_y + 1 == countof (x->a);
        uint32_t next = islast ? 0 : addblock (M);

        if (!islast)
            test (y, again (place), next);

        bindto (y, again (place), ismoved, mode);

        if (!i_y)
            last = g->vars.n;
        else if (g->vars.n - last != last - first)
            fail (pos_ (y), "all patterns with `|` need the same names");

        for (uint32_t i = last; i_y && i < g->vars.n; i++)
        {
            struct var new = g->vars.at[i];
            uint32_t k = first;

            while (k < last
                   && (g->vars.at[k].name != new.name
                       || g->vars.at[k].mark != new.mark))
                k++;

            uint32_t to = k < last ? g->vars.at[k].local : 0;

            if (!to || M->locals.at[to].type != M->locals.at[new.local].type)
                fail (pos_ (y), "`%s` is not the same in all patterns with `|`",
                      textof (new.name));

            storeto (placeof (to), loadfrom (placeof (new.local), x->pos),
                     x->pos);
        }

        g->vars.n = last;
        jump (end);
        g->cur = islast ? end : next;
    }
}

/* Set the names in N as MODE says.  */
static void
bindto (node_t n, uint32_t place, bool ismoved, int mode)
{
    type_t t = placetype (place);
    node_t inner = unnamed (n);
    bool isdrop = ismoved && layout (t)->isdrop;

    if (inner != n)
    {
        bool isboth = names (inner, t, false);

        if (isboth && !mode && !layout (t)->iscopy)
            fail (pos_ (n),
                  "the value moves to `%s`, so its parts can have no "
                  "names; borrow it",
                  textof (N (n)->a));

        bindone (n, again (place), mode);

        if (isboth)
            bindto (N (n)->b, place, ismoved, mode);

        return;
    }

    struct look l = look (n, t);
    const tree_t *x = N (n);

    switch (l.shape)
    {
    case a_all:
        if (n && x->kind == n_bind)
            bindone (n, place, mode);
        else if (isdrop)
            put (s_drop, n ? x->pos : 0)->place = place;
        break;

    case a_ref:
    {
        bool ismut = T (baseof (t))->ismut && (!mode || mode == m_mut);

        bindto (n, deref (place), false, ismut ? m_mut : m_ref);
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

    case a_list:
        isdrop = isdrop && !ismoving (n, t);
        ismoved = ismoved && !isdrop;

        for (uint32_t i = 0; i < l.n; i++)
            if (ismoved || names (l.inner[i], itemof (l.types, i), false))
                bindto (l.inner[i], part (&l, again (place), i), ismoved, mode);

        if (l.name)
            bindrest (&l, again (place), mode);

        /* What `..` leaves out.  */
        else if (ismoved && l.rest >= 0 && layout (t)->isdrop)
            dropsome (again (place), l.rest,
                      T (baseof (t))->value - (l.n - l.rest), x->pos);

        if (isdrop)
            put (s_drop, x->pos)->place = place;
        break;

    case a_some:
        if (names (n, t, false))
            bindsome (n, place, ismoved, mode);
        else if (isdrop)
            put (s_drop, x->pos)->place = place;
        break;
    }
}

void
bindall (node_t n, uint32_t place, bool ismoved)
{
    bindto (n, place, ismoved, m_take);
}

void
takeapart (node_t n, uint32_t place, uint32_t pos)
{
    bool ismoved = ismoving (n, placetype (place));

    if (ismoved)
    {
        uint32_t l = keep (loadfrom (place, pos), pos);

        M->locals.at[l].isapart = true;
        place = placeof (l);
    }

    bindall (n, place, ismoved);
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

/* Add the ROW with N as its first pattern, or one row for each of several.  */
static void
spread (struct rows *to, node_t n, const node_t *row, uint32_t width)
{
    n = unnamed (n);

    if (n && N (n)->kind == n_alt)
        each (x, N (n)->a)
            spread (to, x, row, width);
    else
        addrow (to, &n, 1, row, width);
}

static bool covers (const struct rows *r, const type_t *of);

/* Return whether the rows of R that fit variant I of a T, whose parts have the
   types in PARTS, cover everything.  If AT is not NULL, it is the number that
   has to fit.  */
static bool
coverspart (const struct rows *r, const type_t *of, type_t t, int i,
            list_t parts, const wide_t *at)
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
        wide_t low, high;

        if (l.shape == a_all)
            addrow (&next, NULL, n, row, r->width);
        else if (l.shape == a_make && l.variant == i)
            addrow (&next, l.inner, n, row, r->width);
        else if (l.shape == a_list && (l.rest < 0 ? l.n == n : l.n <= n))
        {
            /* What `..` stands for is there, and fits all.  */
            uint32_t before = l.rest < 0 ? n : (uint32_t)l.rest;
            node_t all[n + 1];

            memset (all, 0, sizeof all);
            memcpy (all, l.inner, before * sizeof *all);
            memcpy (all + n - (l.n - before), l.inner + before,
                    (l.n - before) * sizeof *all);
            addrow (&next, all, n, row, r->width);
        }
        else if (l.shape == a_value && N (row[0])->kind == n_bool
                 && (int)N (row[0])->a == i)
            addrow (&next, NULL, 0, row, r->width);
        else if (l.shape == a_value && at && span (row[0], t, &low, &high)
                 && low <= *at && *at <= high)
            addrow (&next, NULL, 0, row, r->width);
    }

    bool good = covers (&next, inner);

    vecdrop (&next.cells);

    return good;
}

/* Return whether the rows of R, whose first patterns are lists of a T, cover
   all lengths that it can have.  */
static bool
coverslists (const struct rows *r, const type_t *of, type_t t)
{
    uint32_t before = 0, behind = 0, most = 0, from = 0;
    bool isarray = T (t)->kind == t_array;

    for (uint32_t k = 0; k < r->n; k++)
    {
        struct look l = look (r->cells.at[(size_t)k * r->width], t);

        if (l.shape != a_list)
            continue;

        if (l.rest < 0)
            most = l.n + !isarray > most ? l.n + !isarray : most;
        else
        {
            before = (uint32_t)l.rest > before ? (uint32_t)l.rest : before;
            behind = l.n - l.rest > behind ? l.n - l.rest : behind;
        }
    }

    /* Longer ones have nothing more that a pattern looks at.  */
    most = before + behind > most ? before + behind : most;

    if (isarray)
        from = most = T (t)->value < most ? (uint32_t)T (t)->value : most;

    type_t types_[most + 1];

    for (uint32_t i = 0; i < most; i++)
        types_[i] = T (t)->of;

    for (uint32_t n = from; n <= most; n++)
        if (!coverspart (r, of, t, -2, listof (types_, n), NULL))
            return false;

    return true;
}

/* Return whether the rows of R cover all numbers of the type T.  */
static bool
coversnumbers (const struct rows *r, const type_t *of, type_t t)
{
    /* Only rows for all numbers are sure to fit.  */
    if (coverspart (r, of, t, -2, 0, NULL))
        return true;

    if (T (t)->kind != t_int || T (t)->bits > 64)
        return false;

    /* Something changes only where a pattern begins, or behind its end.  */
    wide_t low = typemin (t), high;

    if (!coverspart (r, of, t, -2, 0, &low))
        return false;

    for (uint32_t k = 0; k < r->n; k++)
    {
        node_t n = r->cells.at[(size_t)k * r->width];

        if (look (n, t).shape != a_value || !span (n, t, &low, &high))
            continue;

        high++;

        if ((low >= typemin (t) && low <= typemax (t)
             && !coverspart (r, of, t, -2, 0, &low))
            || (high <= typemax (t) && high >= typemin (t)
                && !coverspart (r, of, t, -2, 0, &high)))
            return false;
    }

    return true;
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
    bool isref = false, ismade = false, isbool = false, islist = false, good;

    for (uint32_t k = 0; k < r->n; k++)
    {
        const node_t *row = r->cells.at + (size_t)k * r->width;

        spread (&flat, row[0], row, r->width);
    }

    for (uint32_t k = 0; k < flat.n; k++)
    {
        node_t n = flat.cells.at[(size_t)k * r->width];
        struct look l = look (n, t);

        isref |= l.shape == a_ref;
        ismade |= l.shape == a_make;
        islist |= l.shape == a_list;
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
                               T (itemof (T (t)->fields, i))->args, NULL);
    }
    else if (ismade)
        good = coverspart (
            &flat, of, t, -1,
            T (t)->kind == t_tuple ? T (t)->args : layout (t)->fields, NULL);
    else if (islist)
        good = coverslists (&flat, of, t);
    else if (isbool)
        good = coverspart (&flat, of, t, 0, 0, NULL)
               && coverspart (&flat, of, t, 1, 0, NULL);
    else
        good = coversnumbers (&flat, of, t);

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

/* Go to NO unless the condition of the arm Y holds.  If it moves the value in
   PLACE, its names stand for the parts of this until then.  */
static void
whether (const tree_t *y, uint32_t place, bool ismoved, uint32_t no)
{
    uint32_t yes = addblock (M), held = 0;

    if (ismoved)
        held = keep (refto (again (place), false, y->pos), y->pos);

    bindto (y->a, again (place), false, ismoved ? m_alias : m_take);
    cond (y->b, yes, no);
    g->cur = yes;

    /* This use keeps the condition from changing what the arm takes.  */
    if (ismoved)
        keep (loadfrom (placeof (held), y->pos), y->pos);
}

/* Move the value in PLACE, a T, to the arm Y, which takes it apart.  */
static void
takearm (const tree_t *y, uint32_t place, type_t t)
{
    uint32_t whole = addlocal (M, t, 0, y->pos), n = g->vars.n;

    storeto (placeof (whole), loadfrom (again (place), y->pos), y->pos);
    M->locals.at[whole].isapart = true;
    bindall (y->a, placeof (whole), true);

    /* Whether a name is used counts for both of its locals.  */
    for (uint32_t i = n; y->b && i < g->vars.n; i++)
    {
        local_t *old = M->locals.at + g->vars.at[i - (g->vars.n - n)].local;

        M->locals.at[g->vars.at[i].local].isread |= old->isread;
        old->isread = true;
    }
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
        uint32_t next = addblock (m);

        enter ();
        g->tag = tag;
        g->tagof = tagat;
        g->start = i_arm ? 0 : first;
        test (y->a, again (p), next);
        tag = g->tag;
        tagat = g->tagof;
        g->tag = g->start = 0;

        bool ismoved = ismoving (y->a, of);

        if (y->b)
        {
            whether (y, p, ismoved, next);

            /* A condition may change the value.  */
            tag = 0;
        }
        else
        {
            if (!ismoved)
                bindall (y->a, again (p), false);

            push (&r.cells, y->a);
            r.n++;
        }

        if (ismoved)
            takearm (y, p, of);

        meet (expr (y->c, t), &l, &t, x->pos, pos_ (y->c));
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

    return met (l, t, x->pos);
}
