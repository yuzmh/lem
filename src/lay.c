/* lay.c - Where the parts of a type are in memory.

   Part of the Melo project, under the MIT License.
   SPDX-License-Identifier: MIT.  */

#include "melo.h"
#include <string.h>

/* Layout.  */

/* Return N rounded up to a multiple of TO.  */
static uint64_t
roundup (uint64_t n, uint64_t to)
{
    return (n + to - 1) / to * to;
}

/* Add what a part X means for all of T.  */
static void
include (typeinfo_t *t, const typeinfo_t *x)
{
    t->iscopy &= x->iscopy;
    t->isdrop |= x->isdrop;
    t->hasref |= x->hasref;
    t->haslink |= x->haslink;
    t->hasatomic |= x->hasatomic;
    t->feats |= x->feats;

    if (x->align > t->align)
        t->align = x->align;
}

/* Place the FIELDS of T one after another.  Unless they are KEPT in this order,
   those with a larger alignment come first, so that there are no gaps.  */
static void
arrange (typeinfo_t *t, list_t fields, bool iskept)
{
    uint32_t n = countof (fields), offsets[n + 1];

    for (uint32_t i = 0; i < n; i++)
        include (t, layout (itemof (fields, i)));

    if (t->ispacked)
        t->align = 1;

    for (uint32_t align = iskept || t->ispacked ? 1 : 16; align; align /= 2)
        for (uint32_t i = 0; i < n; i++)
        {
            const typeinfo_t *x = T (itemof (fields, i));

            if (!iskept && !t->ispacked && x->align != align)
                continue;

            t->size = t->ispacked ? t->size : roundup (t->size, x->align);
            offsets[i] = t->size;

            if (x->size > INT32_MAX - t->size)
                fail (0, "a type has more than 2 GB");

            t->size += x->size;
        }

    t->fields = fields;
    t->places = listof (offsets, n);
}

/* Return whether the attributes of T ask for this ARG of NAME.  */
static bool
isasked (const typeinfo_t *t, sym_t name, sym_t arg)
{
    node_t a = attrof (D (t->decl)->attrs, name);

    if (a)
        each (x, N (a)->b)
            if (N (x)->kind == n_name && N (x)->a == arg)
                return true;

    return false;
}

/* Values that a type never has.  */

__typeof__ (niches) niches;

/* Return the largest number in LIST, or 0.  */
static uint32_t
largest (list_t list)
{
    uint32_t most = 0;

    each (x, list)
        if (x > most)
            most = x;

    return most;
}

/* Set S to COUNT values from FIRST on, and return whether NEED fit.  */
static bool
spare (niche_t *s, type_t as, uint64_t first, uint64_t count, uint64_t need)
{
    *s = (niche_t){ .as = as, .first = first, .count = count };

    return count >= need;
}

/* Look in T for NEED values that a part of it never has.  Set AT to where this
   part is.  */
static bool
sparein (type_t t, uint64_t need, niche_t *s, uint64_t *at)
{
    const typeinfo_t *x = layout (t);

    *at = 0;

    if (x->ispacked || !x->size)
        return false;

    switch (x->kind)
    {
    case t_bool:
        return spare (s, ty_u8, 2, 254, need);

    case t_ref:
        if (need == 1)
            return spare (s, t, 0, 1, 1);

        if (!isfat (t) || T (x->of)->kind == t_dyn)
            return false;

        /* No length is above half of all numbers.  */
        *at = target.word;

        return spare (s, ty_usize, mostsize + 1, mostsize, need);

    case t_fn:
        return spare (s, t, 0, 1, need);

    case t_refine:
    {
        type_t base = baseof (t);
        wide_t low, high;

        if (T (base)->kind != t_int || T (base)->bits > 64)
            return sparein (x->of, need, s, at);

        limitsof (t, &low, &high);

        return spare (s, base, (uint64_t)(high + 1),
                      (uint64_t)(typemax (base) - high), need)
               || spare (s, base, (uint64_t)typemin (base),
                         (uint64_t)(low - typemin (base)), need);
    }

    case t_enum:
    {
        *at = x->tagat;

        if (x->niche)
        {
            const niche_t *y = niches.at + x->niche;
            uint32_t used = countof (x->fields) - 1;

            return spare (s, y->as, y->first + used, y->count - used, need);
        }

        uint32_t most = largest (x->numbers);
        type_t tag = tagof (t);

        return spare (s, tag, (uint64_t)most + 1,
                      (uint64_t)(typemax (tag) - most), need);
    }

    case t_array:
        return x->value && sparein (x->of, need, s, at);

    case t_struct:
        /* Another thread may change it at any time.  */
        if (attrof (D (x->decl)->attrs, name_atomic))
            return false;

        /* Fall through.  */
    case t_tuple:
    case t_closure:
        each (f, x->fields)
            if (sparein (f, need, s, at))
            {
                *at += itemof (x->places, i_f);

                return true;
            }
    }

    return false;
}

/* Return how many bytes the fields of T reach, without those behind them that
   only make its size a multiple of its alignment.  */
static uint64_t
reach (const typeinfo_t *t)
{
    uint64_t most = 0;

    each (f, t->fields)
    {
        uint64_t end = itemof (t->places, i_f) + T (f)->size;

        if (T (f)->size && end > most)
            most = end;
    }

    return most;
}

/* Leave out the tag of the enum T, whose variants are PARTS, if a part of the
   largest one can tell which it is.  Return whether this is so, and it makes T
   smaller than SIZE.  */
static bool
arrangeniche (typeinfo_t *t, list_t parts, uint64_t size)
{
    uint32_t n = countof (parts), big = 0, offsets[n + 1];
    niche_t s;
    uint64_t at;

    each (p, parts)
        if (reach (T (p)) > reach (T (itemof (parts, big))))
            big = i_p;

    /* Other numbers than 0, 1, 2 would need a table.  */
    each (x, t->numbers)
        if (n > 2 && x != i_x)
            return false;

    const typeinfo_t *most = T (itemof (parts, big));

    if (n < 2 || roundup (reach (most), t->align) >= size
        || !sparein (itemof (parts, big), n - 1, &s, &at))
        return false;

    uint64_t end = at + layout (s.as)->size;

    if (T (s.as)->kind == t_ref)
        end = at + target.word;

    each (p, parts)
    {
        const typeinfo_t *x = T (p);
        uint64_t behind = roundup (end, x->align);

        if (i_p == big || reach (x) <= at)
            offsets[i_p] = 0;
        else if (behind + reach (x) <= roundup (reach (most), t->align))
            offsets[i_p] = (uint32_t)behind;
        else
            return false;
    }

    s.big = big;
    t->niche = niches.n;
    niches.at[niches.n++] = s;
    t->tagat = (uint32_t)at;
    t->size = roundup (reach (most), t->align);
    t->places = listof (offsets, n);

    return true;
}

uint32_t
tagsize (type_t t)
{
    const typeinfo_t *x = T (t);

    return !x->niche ? T (tagof (t))->bits / 8
           : T (niches.at[x->niche].as)->kind == t_int
               ? T (niches.at[x->niche].as)->bits / 8
               : target.word;
}

uint32_t
readtag (type_t t, const char *from)
{
    const typeinfo_t *x = T (t);
    uint64_t is = 0;

    memcpy (&is, from + x->tagat, tagsize (t));

    if (!x->niche)
        return (uint32_t)is;

    const niche_t *s = niches.at + x->niche;
    uint32_t size = tagsize (t), v = s->big;
    uint64_t k = is - s->first;

    if (size < 8)
        k &= (UINT64_C (1) << 8 * size) - 1;

    if (k < countof (x->fields) - 1)
        v = (uint32_t)k + (k >= s->big);

    return itemof (x->numbers, v);
}

bool
tagfor (type_t t, uint32_t v, uint64_t *is)
{
    const typeinfo_t *x = T (t);
    const niche_t *s = niches.at + x->niche;

    *is = x->niche ? s->first + v - (v > s->big) : itemof (x->numbers, v);

    return !x->niche || v != s->big;
}

void
turn (type_t t, char *at)
{
    const typeinfo_t *x = layout (t);
    uint32_t size = 0;

    switch (x->kind)
    {
    case t_bool:
    case t_int:
    case t_float:
        size = x->size;
        break;

    case t_ref:
    case t_ptr:
        /* An address gets its bytes from the linker.  */
        if (isfat (t))
            turn (ty_usize, at + target.word);

        if (x->kind == t_ptr)
            turn (ty_usize, at);
        return;

    case t_fn:
        return;

    case t_refine:
        turn (x->of, at);
        return;

    case t_array:
        for (uint64_t i = 0; i < x->value; i++)
            turn (x->of, at + i * layout (x->of)->size);
        return;

    case t_enum:
    {
        uint32_t tag = readtag (t, at), v = 0;

        while (v + 1 < countof (x->numbers) && itemof (x->numbers, v) != tag)
            v++;

        turn (itemof (x->fields, v), at + itemof (x->places, v));

        /* The largest variant has its own field there.  */
        if (x->niche && v == niches.at[x->niche].big)
            return;

        at += x->tagat;
        size = tagsize (t);
        break;
    }

    default:
        each (f, x->fields)
            turn (f, at + itemof (x->places, i_f));
        return;
    }

    for (uint32_t i = 0; i < size / 2; i++)
    {
        char one = at[i];

        at[i] = at[size - 1 - i];
        at[size - 1 - i] = one;
    }
}

bool
haspointerat (type_t t, uint64_t at)
{
    const typeinfo_t *x = layout (t);

    if (at >= x->size)
        return false;

    switch (x->kind)
    {
    case t_ref:
    case t_ptr:
        return !at || (at == target.word && T (x->of)->kind == t_dyn);

    case t_fn:
        return true;

    case t_refine:
        return haspointerat (x->of, at);

    case t_array:
        return haspointerat (x->of, at % layout (x->of)->size);
    }

    each (f, x->fields)
    {
        uint32_t from = itemof (x->places, i_f);

        if (at >= from && haspointerat (f, at - from))
            return true;
    }

    return false;
}

/* Fail unless the only field of T is what a processor changes at once.  */
static void
checkatomic (typeinfo_t *t)
{
    type_t of = countof (t->fields) == 1 ? itemof (t->fields, 0) : 0;
    const typeinfo_t *x = T (baseof (of));

    if ((x->kind != t_int || x->bits > 64) && x->kind != t_bool
        && (x->kind != t_ptr || isfat (of)))
        fail (0, "an atomic is an integer of up to 64 bits, a bool or a "
                 "pointer");

    if (t->size > target.atomic)
        fail (0, "%s has no atomics of %u bits", target.name,
              (unsigned)t->size * 8);

    t->align = (uint32_t)t->size;
    t->iscopy = false;
    t->hasatomic = true;
}

/* Set the layout of the struct or enum T.  */
static void
arrangenamed (typeinfo_t *t, type_t number)
{
    list_t parts = partsof (number);
    list_t attrs = D (t->decl)->attrs;
    node_t align = attrof (attrs, name_align);
    bool isrepr = attrof (attrs, name_repr) != 0;

    t->isown = dropof (number) != 0;
    t->ispacked = attrof (attrs, name_packed) != 0;

    if (t->kind == t_struct)
    {
        arrange (t, parts, isasked (t, name_repr, name_c));

        if (attrof (attrs, name_atomic))
            checkatomic (t);
    }
    else
    {
        uint32_t n = countof (parts), offsets[n + 1];

        t->numbers = numbersof (number);
        t->state = 2;

        uint32_t tag = layout (tagof (number))->size;
        uint64_t most = tag, end = 0;

        t->state = 1;
        t->align = 1;
        t->fields = parts;

        each (p, parts)
        {
            include (t, layout (p));

            if (reach (T (p)) > end)
                end = reach (T (p));
        }

        if (isrepr)
        {
            /* In C, the values are a union behind the tag.  */
            if (t->align > most)
                most = t->align;

            for (uint32_t i = 0; i < n; i++)
            {
                offsets[i] = (uint32_t)most;

                if (most + T (itemof (parts, i))->size > t->size)
                    t->size = most + T (itemof (parts, i))->size;
            }

            if (!end)
                t->size = tag;
        }
        else
        {
            /* Behind all fields, the tag often takes bytes that are free.  */
            memset (offsets, 0, sizeof offsets);
            t->tagat = (uint32_t)roundup (end, tag);
            t->size = t->tagat + tag;
        }

        t->places = listof (offsets, n);

        uint32_t all = t->align > tag ? t->align : tag;

        if (isrepr || !arrangeniche (t, parts, roundup (t->size, all)))
            t->align = all;
    }

    if (align)
    {
        uint32_t want = attrnumber (align, 4096);

        if (want > t->align)
            t->align = want;
    }

    if (!D (t->decl)->iscopy)
        t->iscopy = false;
    else if ((!t->iscopy && !countof (t->args)) || t->isown)
        fail (D (t->decl)->node ? N (D (t->decl)->node)->pos : 0,
              "`%s` cannot be Copy, because %s", typetext (number),
              t->isown ? "it has a function `drop`"
                       : "one of its fields is not");

    t->isdrop |= t->isown;

    if (t->ispacked && t->isdrop)
        fail (N (D (t->decl)->node)->pos,
              "a packed struct cannot have fields that are dropped");
}

/* Add T and all types that are in it to ALL, with ISFAR also those behind
   references.  */
static void
collect (type_t t, bool isfar, nums_t *all)
{
    const typeinfo_t *x = layout (t);

    for (uint32_t i = 0; i < all->n; i++)
        if (all->at[i] == t)
            return;

    push (all, t);

    if (x->kind == t_ptr || x->kind == t_array || x->kind == t_slice
        || x->kind == t_refine || (isfar && x->kind == t_ref))
        collect (x->of, isfar, all);

    each (f, x->fields)
        collect (f, isfar, all);

    /* Its memory may have them without a field that says so.  */
    if (x->kind == t_struct || x->kind == t_enum)
        each (a, x->args)
            if (T (a)->kind != t_value)
                collect (a, isfar, all);
}

bool
borrowing (type_t t)
{
    typeinfo_t *x = layout (t);

    if (!x->borrows)
    {
        nums_t all = { 0 };
        bool is = false;

        collect (t, false, &all);

        for (uint32_t i = 0; i < all.n; i++)
            is |= T (all.at[i])->hasref || T (all.at[i])->kind == t_dyn;

        x->borrows = is ? 2 : 1;
        vecdrop (&all);
    }

    return x->borrows == 2;
}

/* Return whether the struct T has a pointer in a field, and an argument that
   borrows, which may be what the pointer leads to.  */
static bool
ishiding (const typeinfo_t *t)
{
    bool ispointing = false, isborrowing = false;

    if (t->kind != t_struct)
        return false;

    each (f, t->fields)
        ispointing |= T (f)->kind == t_ptr;

    if (ispointing)
        each (a, t->args)
            isborrowing |= T (a)->kind != t_value && borrowing (a);

    return isborrowing;
}

bool
canstore (type_t t)
{
    nums_t all = { 0 };
    bool is = false;

    /* Whoever has only a pointer looks after it.  */
    if (T (baseof (t))->kind != t_ptr && borrowing (t))
        collect (t, true, &all);

    for (uint32_t i = 0; i < all.n && !is; i++)
    {
        const typeinfo_t *x = T (all.at[i]);

        /* What a raw pointer leads to can change behind a `&`, too.  */
        is = x->kind == t_dyn || (x->hasatomic && borrowing (all.at[i]))
             || ((x->kind == t_ptr || (x->kind == t_ref && x->ismut))
                 && borrowing (x->of))
             || ishiding (x);
    }

    vecdrop (&all);

    return is;
}

bool
borrowsdeep (type_t t)
{
    nums_t all = { 0 };
    bool is = false;

    collect (t, false, &all);

    for (uint32_t i = 0; i < all.n && !is; i++)
    {
        const typeinfo_t *x = T (all.at[i]);

        is = x->kind == t_dyn || (x->kind == t_ref && borrowing (x->of));
    }

    vecdrop (&all);

    return is;
}

bool
keepsown (type_t t)
{
    typeinfo_t *x = layout (t);

    if (!x->keeps)
    {
        nums_t own = { 0 }, all = { 0 };
        bool is = false;

        collect (t, false, &own);
        collect (t, true, &all);

        for (uint32_t i = 0; i < all.n && !is; i++)
        {
            const typeinfo_t *y = T (all.at[i]);
            type_t to = y->kind == t_ref ? y->of : 0;

            while (to && (T (to)->kind == t_slice || T (to)->kind == t_array))
                to = T (to)->of;

            to = to == ty_str ? ty_u8 : to;
            is = y->kind == t_dyn;

            for (uint32_t k = 0; k < own.n; k++)
                is |= own.at[k] == to;
        }

        x->keeps = is ? 2 : 1;
        vecdrop (&own);
        vecdrop (&all);
    }

    return x->keeps == 2;
}

/* The numbers that refinements allow.  */
struct limits
{
    wide_t low, high;
};

static vec (struct limits) limits;

/* Narrow X by the condition N, whose names mean what E says.  */
static void
narrow (struct limits *x, node_t n, type_t t, const env_t *e)
{
    const tree_t *c = N (n);

    if (c->kind != n_bin)
        return;

    if (c->op == o_both)
    {
        narrow (x, c->a, t, e);
        narrow (x, c->b, t, e);
        return;
    }

    if (c->op < o_eq || c->op > o_ge)
        return;

    bool isleft = identof (c->a) == name_self;
    node_t to = isleft ? c->b : c->a;

    /* Only what surely is a constant.  */
    if ((!isleft && identof (c->b) != name_self) || identof (to) == name_self
        || (N (to)->kind != n_int
            && (N (to)->kind != n_name || N (to)->b || N (to)->c)))
        return;

    wide_t v = wrap (t, numberof (to, t, e));
    op_t op = (op_t)c->op;

    if (!isleft)
        op = op == o_lt   ? o_gt
             : op == o_le ? o_ge
             : op == o_gt ? o_lt
             : op == o_ge ? o_le
                          : op;

    if (op == o_eq || op == o_le || op == o_lt)
        x->high = v - (op == o_lt) < x->high ? v - (op == o_lt) : x->high;

    if (op == o_eq || op == o_ge || op == o_gt)
        x->low = v + (op == o_gt) > x->low ? v + (op == o_gt) : x->low;

    /* Not one of both ends.  */
    if (op == o_ne)
    {
        x->low += v == x->low;
        x->high -= v == x->high;
    }
}

void
limitsof (type_t t, wide_t *low, wide_t *high)
{
    const typeinfo_t *x = T (t);

    if (x->kind == t_refine && x->value)
    {
        *low = limits.at[x->value - 1].low;
        *high = limits.at[x->value - 1].high;
        return;
    }

    t = baseof (t);
    *low = T (t)->kind == t_bool ? 0 : typemin (t);
    *high = T (t)->kind == t_bool ? 1 : typemax (t);
}

/* The types whose layout is in work, and how many errors there were before.  */
struct begun
{
    type_t t;
    uint32_t errors;
};

static vec (struct begun) begun;

/* Fail, as the layout of T needs itself.  */
static _Noreturn void
endless (type_t t)
{
    const typeinfo_t *x = T (t);

    /* An error in it left it in this state, and is all there is to say.  */
    for (uint32_t i = begun.n; i-- > 0;)
        if (begun.at[i].t == t && begun.at[i].errors != errors)
            leave ();

    if (x->kind == t_gen)
        fail (N (D (F (gens.at[x->value].make)->decl)->node)->pos,
              "a generator cannot contain itself");

    fail (N (D (x->decl)->node)->pos, "`%s` contains itself; use a pointer",
          typetext (t));
}

static typeinfo_t *
makelayout (type_t number)
{
    typeinfo_t *t = T (number);

    if (t->state == 1)
        endless (number);

    uint32_t level = begun.n;

    push (&begun, (struct begun){ number, errors });
    t->state = 1;
    t->align = 1;
    t->iscopy = true;

    switch (t->kind)
    {
    case t_bool:
        t->size = 1;
        break;

    case t_tree:
    case t_int:
    case t_float:
        t->size = t->bits == 80 ? 16 : t->bits / 8;
        t->align = t->size;
        break;

    case t_ref:
    case t_ptr:
        t->size = target.word * (1 + isfat (number));
        t->align = target.word;
        t->iscopy = t->kind == t_ptr || !t->ismut;
        t->hasref = t->kind == t_ref;
        t->haslink = t->hasref;
        break;

    case t_fn:
        t->size = t->align = target.word;
        t->haslink = true;
        break;

    case t_dyn:
        t->iscopy = false;
        t->isdrop = true;
        t->hasatomic = true;
        break;

    case t_array:
    {
        const typeinfo_t *x = layout (t->of);

        include (t, x);

        if (x->size && t->value > INT32_MAX / x->size)
            fail (0, "`%s` has more than 2 GB", typetext (number));

        t->size = x->size * t->value;
        break;
    }

    case t_slice:
        include (t, layout (t->of));
        break;

    case t_tuple:
    case t_closure:
        arrange (t, t->args, false);
        break;

    case t_gen:
    {
        list_t fields = 0;

        /* Its body may have an error, which nothing here is about.  */
        trap_t trap;

        if (!trapped (&trap))
        {
            untrap (&trap);
            t->state = 0;
            leave ();
        }

        layoutgen (t->value, &fields);
        untrap (&trap);
        arrange (t, fields, false);
        t->isdrop = gens.at[t->value].isdrop;
        t->iscopy = false;
        break;
    }

    case t_struct:
    case t_enum:
        arrangenamed (t, number);
        break;

    case t_refine:
    {
        const typeinfo_t *x = layout (t->of);

        include (t, x);
        t->size = x->size;

        /* The numbers of its condition may need the type.  */
        t->state = 2;

        type_t base = baseof (number);

        if (T (base)->kind == t_int && T (base)->bits <= 64)
        {
            env_t e = envof (t->decl, 0, t->args);
            struct limits new;

            limitsof (t->of, &new.low, &new.high);

            if (N (D (t->decl)->node)->d)
                narrow (&new, N (D (t->decl)->node)->d, base, &e);

            if (new.low <= new.high)
            {
                push (&limits, new);
                t->value = limits.n;
            }
        }
        break;
    }
    }

    t->size = roundup (t->size, t->align);
    begun.n = level;
    __atomic_store_n (&t->state, 2, __ATOMIC_RELEASE);

    return t;
}

typeinfo_t *
newlayout (type_t t)
{
    /* One layout needs others, and only the first one of a thread waits.  */
    static _Thread_local int level;

    typeinfo_t *x = NULL;
    trap_t trap;

    if (!level++)
        takelock (l_layout);

    /* Another thread can have made it by now.  */
    if (trapped (&trap))
        x = T (t)->state == 2 ? T (t) : makelayout (t);

    untrap (&trap);

    if (!--level)
        droplock (l_layout);

    if (!x)
        leave ();

    return x;
}

type_t
tagof (type_t t)
{
    node_t repr = attrof (D (T (t)->decl)->attrs, name_repr);

    /* An enum of C is an int, and others can have a type that they name.  */
    if (repr)
    {
        node_t x = itemof (N (repr)->b, 0);
        type_t to = N (x)->kind == n_name ? typeby (N (x)->a) : 0;

        if (T (to)->kind == t_int && T (to)->bits <= 32 && !T (to)->issigned)
            return to;

        if (N (x)->kind != n_name || N (x)->a != name_c)
            fail (N (x)->pos, "`repr` has `c`, or u8, u16 or u32 for an enum");

        return ty_u32;
    }

    uint32_t most = largest (T (t)->numbers);

    return most < 256 ? ty_u8 : most < 65536 ? ty_u16 : ty_u32;
}

bool
isfat (type_t t)
{
    t = baseof (t);

    if (T (t)->kind != t_ref && T (t)->kind != t_ptr)
        return false;

    uint8_t kind = T (T (t)->of)->kind;

    return isunsized (kind);
}

bool
isscalar (type_t t)
{
    uint8_t kind = T (baseof (t))->kind;

    return kind >= t_bool && kind <= t_fn;
}

void
walklimits (struct store *w)
{
    walkvec (w, &limits);
}

uint32_t
lanesof (type_t t, type_t *of)
{
    uint64_t n = 1;

    while (T (t)->kind == t_array && n && n <= mostlanes)
    {
        n = T (t)->value > mostlanes ? 0 : n * T (t)->value;
        t = T (t)->of;
    }

    *of = t;

    return T (t)->kind >= t_bool && T (t)->kind <= t_float && T (t)->bits <= 64
                   && n <= mostlanes
               ? n
               : 0;
}
