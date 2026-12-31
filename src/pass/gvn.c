/* gvn.c - Finds values that are known, or were computed before.

   Part of the LEM project, under the MIT License.
   SPDX-License-Identifier: MIT

   This is a value numbering over the tree of dominators: each computation is
   looked up among those that always ran before it.  It runs before prove.c,
   which then has fewer checks to look at and knows equal values as one.

   What memory holds is a value as well.  Each number that is read from there
   gets a statement of its own, and nothing else reads memory after this.  So
   two reads of `self.len` are one if nothing between them can write to it.  A
   short list of places and of what is in them tells that.  A write takes those
   out that it could change, and a call nearly all.  Nobody changes what is
   behind a shared reference, so what was read there stays known.

   Which places can be the same follows from the rules of references: what a
   parameter with `&mut` points to is reached by nothing else, but by what was
   made of that parameter.  */

#include "lem.h"

/* The most places whose value is known at the same time, and the most parts of
   a new struct that are.  */
#define mostheld 16
#define mostmade 8

/* What the way to a place begins with.  */
enum root
{
    r_unknown,
    r_local, /* The memory of a local.  */
    r_param, /* What a parameter refers to.  */
    r_raw    /* A pointer that came from memory.  */
};

/* What is known of a local that is a value.  */
struct about
{
    opnd_t same;     /* What it is as well, or 0.  */
    uint32_t place;  /* Where it leads, if it is a new reference, or 0.  */
    opnd_t length;   /* What is behind its address, or 0, */
    uint32_t like;   /* and another reference with the same one, or 0.  */
    uint32_t branch; /* The last one that depends on it, plus 1, or 0.  */
    uint8_t root;
};

/* A way of a branch that nothing else leads to.  Behind it, its condition is
   known.  */
struct branch
{
    uint32_t to;
    bool isfirst;  /* The condition holds there.  */
    uint32_t next; /* Another one with this condition, plus 1.  */
};

/* A computation that ran in BLOCK, and what it gave.  */
struct made
{
    uint32_t block;
    stmt_t s;
    opnd_t is;
    uint32_t next; /* Another one with the same hash, plus 1.  */
};

/* What is in PLACE, or if ISTAG, the number of the variant there.  */
struct held
{
    uint32_t place;
    opnd_t is;
    bool istag;
};

struct finder
{
    mir_t *m;
    vec (struct about) values;
    map_t first; /* The last computation with a hash, plus 1.  */
    vec (struct made) all;
    vec (struct branch) branches;

    vec (struct held) memory; /* What each block knew at its end.  */

    struct
    {
        uint32_t at, n;
    } *ends, now; /* Where that is, and the same for this block.  */

    bool hasraw; /* A reference became a pointer.  */

    uint32_t b;   /* The block in work, */
    stmts_t list; /* its new statements, */
    uint32_t pos; /* and where the old one is.  */
    bool isnew;   /* A branch is gone.  */
};

/* Return what O is in the end.  */
static opnd_t
follow (const struct finder *x, opnd_t o)
{
    for (uint32_t l; (l = valuein (x->m, o)) && x->values.at[l].same;)
        o = x->values.at[l].same;

    return o;
}

static void
followopnd (mir_t *m, opnd_t *o, void *data)
{
    (void)m;
    *o = follow (data, *o);
}

/* Computations.  */

/* Return the constant that O is, or NULL.  */
static const constant_t *
constantof (const mir_t *m, opnd_t o)
{
    const constant_t *c
        = kindof (o) == v_const ? m->constants.at + indexof (o) : NULL;

    return c && c->kind == c_bits ? c : NULL;
}

/* Return a number for O that is the same for the same value, or 0 if its value
   can change.  */
static uint64_t
hashvalue (const mir_t *m, opnd_t o)
{
    uint32_t l = valuein (m, o);

    if (l)
        return l;

    const constant_t *c = constantof (m, o);

    if (!c)
        return 0;

    uint64_t parts[]
        = { (uint64_t)c->bits, (uint64_t)(c->bits >> 64), baseof (c->type) };

    return hashof (parts, sizeof parts, 3) | UINT64_C (1) << 63;
}

/* Return whether A and B are the same value.  */
static bool
isequal (const mir_t *m, opnd_t a, opnd_t b)
{
    if (a == b)
        return true;

    uint32_t l = valuein (m, a);

    if (l || valuein (m, b))
        return l && l == valuein (m, b);

    const constant_t *x = constantof (m, a), *y = constantof (m, b);

    return x && y && x->bits == y->bits && baseof (x->type) == baseof (y->type);
}

/* Return what S, a computation with integers, always gives, or 0.  */
static opnd_t
folded (mir_t *m, const stmt_t *s)
{
    const constant_t *a = constantof (m, s->a), *b = constantof (m, s->b);
    type_t of = baseof (opndtype (m, s->a));
    uwide_t v;

    if (s->kind == s_math && T (of)->kind <= t_int && a && (b || !s->b)
        && !a->isfar && !(b && b->isfar))
        return addbits (
            m, m->places.at[s->dst].type,
            foldmath ((enum native)s->op, of, a->bits, b ? b->bits : 0));

    type_t to = baseof (m->places.at[s->dst].type);

    if (s->kind == s_cast && !s->op && a && !a->isfar && T (of)->kind <= t_int
        && T (to)->kind == t_int)
        return addbits (m, m->places.at[s->dst].type,
                        wrap (to, wrap (of, a->bits)));

    if (s->kind != s_bin || (T (of)->kind != t_int && T (of)->kind != t_bool))
        return 0;

    if (a && b)
    {
        bool isfar = a->isfar || b->isfar;

        if (!fold (s, of, a->bits, b->bits, &v))
            return 0;

        opnd_t o = addbits (m, m->places.at[s->dst].type, v);

        m->constants.at[indexof (o)].isfar = isfar;

        return o;
    }

    if (!b || T (of)->kind != t_int)
        return 0;

    /* X and a number that changes nothing.  */
    switch ((op_t)s->op)
    {
    case o_add:
    case o_addw:
    case o_sub:
    case o_subw:
    case o_shl:
    case o_shr:
    case o_or:
    case o_xor:
        return !b->bits && valuein (m, s->a) ? s->a : 0;
    case o_mul:
    case o_mulw:
    case o_div:
        return b->bits == 1 && valuein (m, s->a) ? s->a : 0;
    default:
        return 0;
    }
}

/* Return whether A and B are the same place.  */
static bool
issame (const mir_t *m, uint32_t a, uint32_t b)
{
    const place_t *x = m->places.at + a, *y = m->places.at + b;

    return x->local == y->local && x->n == y->n
           && (x->first == y->first
               || !memcmp (m->projs.at + x->first, m->projs.at + y->first,
                           x->n * sizeof *m->projs.at));
}

/* Return where the result of S belongs, which is 0 if nothing before it in
   block B computes or checks the same, or NULL if it can change.  What S reads
   from memory stays the same.  */
static opnd_t *
before (struct finder *x, const stmt_t *s)
{
    const mir_t *m = x->m;
    uint64_t u = 0, w = s->b ? hashvalue (m, s->b) : 1;

    if (s->place)
    {
        const place_t *p = m->places.at + s->place;

        u = hashof (m->projs.at + p->first, p->n * sizeof *m->projs.at,
                    p->local);
    }
    else
        u = hashvalue (m, s->a);

    if (!u || !w)
        return NULL;

    uint32_t type = s->dst ? baseof (m->places.at[s->dst].type) : 0;
    uint64_t parts[] = { u, w, (uint64_t)type << 32 | s->kind << 8 | s->op };
    uint32_t *at = mapat (&x->first, hashof (parts, sizeof parts, 5) | 1);

    for (uint32_t i = *at; i; i = x->all.at[i - 1].next)
    {
        struct made *y = x->all.at + i - 1;

        if (y->s.kind == s->kind && y->s.op == s->op
            && (s->place
                    ? issame (m, y->s.place, s->place)
                    : isequal (m, y->s.a, s->a) && isequal (m, y->s.b, s->b))
            && (!s->dst || baseof (m->places.at[y->s.dst].type) == type)
            && dominates (m, y->block, x->b))
            return &y->is;
    }

    push (&x->all, (struct made){ x->b, *s, 0, *at });
    *at = x->all.n;

    return &x->all.at[x->all.n - 1].is;
}

/* Memory.  */

/* Return what the way to P begins with.  */
static enum root
rootof (const struct finder *x, const place_t *p)
{
    if (!p->n || x->m->projs.at[p->first].kind != p_deref)
        return r_local;

    return (enum root)x->values.at[p->local].root;
}

/* Return whether a write to W can change what is in E.  */
static bool
changes (const struct finder *x, uint32_t w, uint32_t e)
{
    const mir_t *m = x->m;
    const place_t *a = m->places.at + w, *b = m->places.at + e;

    if (a->local == b->local)
        return overlap (m, w, e);

    enum root from = rootof (x, a), to = rootof (x, b);

    if (to == r_local)
        return from != r_local && from != r_param
               && m->locals.at[b->local].isborrowed;

    if (to == r_param)
        return from != r_local && from != r_param
               && (from != r_raw || x->hasraw);

    return true;
}

/* Take those out that a write to PLACE can change, or if it is 0, a call.  */
static void
forget (struct finder *x, uint32_t place)
{
    const mir_t *m = x->m;
    uint32_t n = 0;

    for (uint32_t i = 0; i < x->now.n; i++)
    {
        struct held y = x->memory.at[x->now.at + i];
        bool isgone
            = place
                  ? changes (x, place, y.place)
                  : isoutside (m, y.place, 0)
                        || m->locals.at[m->places.at[y.place].local].isborrowed;

        if (!isgone)
            x->memory.at[x->now.at + n++] = y;
    }

    x->now.n = n;
    x->memory.n = x->now.at + n;
}

/* Return what is known to be in PLACE, or 0.  */
static opnd_t
heldin (const struct finder *x, uint32_t place, bool istag)
{
    for (uint32_t i = x->now.n; i-- > 0;)
    {
        const struct held *y = x->memory.at + x->now.at + i;

        if (y->istag == istag && issame (x->m, y->place, place))
            return y->is;
    }

    return 0;
}

/* Note that IS is in PLACE from here on.  */
static void
hold (struct finder *x, uint32_t place, bool istag, opnd_t is)
{
    struct held *first = x->memory.at + x->now.at;

    if (x->now.n == mostheld)
    {
        memmove (first, first + 1, (mostheld - 1) * sizeof *first);
        x->memory.n--;
        x->now.n--;
    }

    push (&x->memory, (struct held){ place, is, istag });
    x->now.n++;
}

/* Begin with what all blocks that lead to the one in work knew.  If one of them
   comes later, this is a loop, which may write to anything.  */
static void
begin (struct finder *x)
{
    const mir_t *m = x->m;
    const block_t *b = m->blocks.at + x->b;
    uint32_t first = b->from.n ? b->from.at[0] : 0;

    x->now.at = x->memory.n;
    x->now.n = 0;

    for (uint32_t k = 0; k < b->from.n; k++)
        if (m->blocks.at[b->from.at[k]].order >= b->order)
            return;

    for (uint32_t i = 0; first && i < x->ends[first].n; i++)
    {
        struct held y = x->memory.at[x->ends[first].at + i];
        bool isheld = true;

        for (uint32_t k = 1; isheld && k < b->from.n; k++)
        {
            const struct held *z = x->memory.at + x->ends[b->from.at[k]].at;
            uint32_t n = x->ends[b->from.at[k]].n;

            isheld = false;

            for (uint32_t j = 0; j < n && !isheld; j++)
                isheld = z[j].istag == y.istag && isequal (m, z[j].is, y.is)
                         && issame (m, z[j].place, y.place);
        }

        if (isheld)
        {
            push (&x->memory, y);
            x->now.n++;
        }
    }
}

/* Reads and writes.  */

/* Return a new local of the type T that is a value.  */
static uint32_t
newvalue (struct finder *x, type_t t)
{
    uint32_t l = addlocal (x->m, t, 0, x->pos);

    x->m->locals.at[l].isvalue = true;
    push (&x->values, (struct about){ 0 });

    return l;
}

/* Return what is in PLACE, which has been through SETTLE, or the number of the
   variant there.  If this is not known, the value TO gets it, or if this is 0,
   a new one.  WAS is the same place behind the reference that led there.  */
static opnd_t
readfrom (struct finder *x, uint32_t place, uint32_t was, bool istag, type_t t,
          uint32_t to)
{
    mir_t *m = x->m;
    const place_t *p = m->places.at + was;
    const typeinfo_t *of = T (baseof (m->locals.at[p->local].type));
    bool isfixed = p->n && m->projs.at[p->first].kind == p_deref
                   && of->kind == t_ref && !of->ismut;
    stmt_t s = { .kind = istag ? s_tag : s_use, .pos = x->pos, .place = was };
    opnd_t *known = isfixed ? before (x, &s) : NULL, is;

    if (known && *known)
        return *known;

    if (!(is = heldin (x, place, istag)))
    {
        to = to ? to : newvalue (x, t);
        is = opnd (v_copy, addplace (m, to));
        s.dst = indexof (is);
        s.place = istag ? place : 0;
        s.a = istag ? 0 : opnd (v_copy, place);
        push (&x->list, s);

        /* A pointer from memory behind another one.  */
        if (T (baseof (t))->kind == t_ptr && isoutside (m, place, 0))
            x->values.at[to].root = r_raw;

        hold (x, place, istag, is);
    }

    if (known)
        *known = is;

    return is;
}

/* Return the local with the value O.  An index and a pointer need one also for
   a constant.  */
static uint32_t
localwith (struct finder *x, opnd_t o, type_t t)
{
    uint32_t l = valuein (x->m, o);

    if (l)
        return l;

    l = newvalue (x, t);
    push (&x->list, (stmt_t){ .kind = s_use,
                              .pos = x->pos,
                              .dst = addplace (x->m, l),
                              .a = o });
    x->values.at[l].same = o;

    return l;
}

/* Return the first local with the same value as the value L.  */
static uint32_t
firstof (struct finder *x, uint32_t l)
{
    for (uint32_t next; (next = valuein (x->m, x->values.at[l].same));)
        l = next;

    if (!x->values.at[l].same)
        return l;

    /* A constant, which has other locals as well.  */
    uint32_t place = addplace (x->m, l);
    stmt_t s = { .kind = s_use, .dst = place, .a = x->values.at[l].same };
    opnd_t *known = before (x, &s);

    if (known && !*known)
        *known = opnd (v_copy, place);

    return known ? valuein (x->m, *known) : l;
}

/* Return PLACE as a way that only depends on values: from a local, or from what
   a pointer refers to, by fields and indices.  Pointers on the way are read
   first.  With WAS, set it to the same place behind the reference that leads
   there.  */
static uint32_t
settle (struct finder *x, uint32_t place, uint32_t *was)
{
    mir_t *m = x->m;
    place_t p = m->places.at[place];
    bool isnew = false;

    if (m->locals.at[p.local].isvalue)
    {
        uint32_t l = p.n ? firstof (x, p.local) : p.local;

        isnew = l != p.local;
        p.local = l;
    }

    for (uint32_t i = 0; i < p.n; i++)
    {
        proj_t step = m->projs.at[p.first + i];
        uint32_t l = step.a;

        if (step.kind == p_deref && (i || !m->locals.at[p.local].isvalue))
        {
            /* The pointer is in memory.  */
            type_t t = m->locals.at[p.local].type;

            for (uint32_t k = 0; k < i; k++)
                t = steptype (t, m->projs.at[p.first + k]);

            push (&m->places, (place_t){ p.local, t, p.first, i });

            uint32_t from, at = settle (x, m->places.n - 1, &from);

            p.local = localwith (x, readfrom (x, at, from, false, t, 0), t);
            p.first += i;
            p.n -= i;
            i = 0;
            isnew = true;
            continue;
        }

        if (step.kind != p_index)
            continue;

        if (m->locals.at[l].isvalue)
            l = firstof (x, l);
        else
        {
            uint32_t at = addplace (m, l);
            type_t t = m->locals.at[l].type;

            l = localwith (x, readfrom (x, at, at, false, t, 0), t);
        }

        if (l == step.a)
            continue;

        uint32_t first = m->projs.n;

        copysteps (m, p.first, p.n);
        m->projs.at[first + i].a = l;
        p.first = first;
        isnew = true;
    }

    if (isnew)
    {
        push (&m->places, p);
        place = m->places.n - 1;
    }

    if (was)
        *was = place;

    /* What a new reference leads to has a name of its own.  */
    if (p.n && m->projs.at[p.first].kind == p_deref
        && x->values.at[p.local].place)
    {
        place_t to = m->places.at[x->values.at[p.local].place];
        uint32_t first = m->projs.n;

        copysteps (m, to.first, to.n);
        copysteps (m, p.first + 1, p.n - 1);
        push (&m->places, (place_t){ to.local, p.type, first, to.n + p.n - 1 });
        place = m->places.n - 1;
    }

    return place;
}

static void
settleopnd (mir_t *m, opnd_t *o, void *data)
{
    struct finder *x = data;
    uint32_t was;

    if (!hasplace (*o))
        return;

    if (valuein (m, *o))
    {
        *o = follow (x, *o);

        return;
    }

    type_t t = m->places.at[indexof (*o)].type;
    uint32_t place = settle (x, indexof (*o), &was);

    *o = isscalar (t) && layout (t)->size
             ? readfrom (x, place, was, false, t, 0)
             : opnd (kindof (*o), place);
}

/* Return what the way through the value O begins with, if that is a pointer. */
static enum root
rootin (const struct finder *x, opnd_t o)
{
    uint32_t l = valuein (x->m, o);

    return l && T (baseof (x->m->locals.at[l].type))->kind == t_ptr
               ? (enum root)x->values.at[l].root
               : r_unknown;
}

/* Let the reference TO have the same length as O.  */
static void
sharelength (struct finder *x, uint32_t to, opnd_t o)
{
    const constant_t *c = constantof (x->m, o);
    uint32_t l = valuein (x->m, o);

    if (l)
    {
        const struct about *from = x->values.at + l;

        x->values.at[to].length = from->length;
        x->values.at[to].like = from->like ? from->like : l;
    }
    else if (kindof (o) == v_const && !c)
    {
        c = x->m->constants.at + indexof (o);

        if (c->kind == c_text)
            x->values.at[to].length = addbits (x->m, ty_usize, lenof (c->a));
    }
}

/* Note what is known of the length behind the reference TO, which is what the
   cast S makes of another one.  */
static void
castlength (struct finder *x, const stmt_t *s, uint32_t to)
{
    mir_t *m = x->m;
    const typeinfo_t *from = T (baseof (opndtype (m, s->a)));
    const typeinfo_t *of = T (baseof (m->locals.at[to].type));

    if (from->kind != t_ref || of->kind != t_ref || T (of->of)->kind == t_dyn)
        return;

    if (T (from->of)->kind == t_array)
        x->values.at[to].length = addbits (m, ty_usize, T (from->of)->value);
    else
        sharelength (x, to, s->a);
}

/* Return what S, which only computes with values and sets the value TO, gives,
   or 0 if that is new.  */
static opnd_t
resultof (struct finder *x, stmt_t *s, uint32_t to)
{
    mir_t *m = x->m;
    opnd_t o, *known;
    uint32_t from;

    switch (s->kind)
    {
    case s_use:
        return s->a;

    case s_len:
        if ((from = valuein (m, s->a)))
        {
            if (x->values.at[from].length)
                return x->values.at[from].length;

            if (x->values.at[from].like)
                s->a = opnd (v_copy, addplace (m, x->values.at[from].like));
        }
        /* Fall through.  */

    case s_bin:
    case s_un:
    case s_math:
    case s_cast:
        if ((o = folded (m, s)))
            return o;

        if ((known = before (x, s)))
        {
            if (*known)
                return *known;

            *known = opnd (v_copy, s->dst);
        }

        if (s->kind == s_cast)
        {
            x->values.at[to].root = rootin (x, s->a);
            castlength (x, s, to);
        }

        return 0;

    case s_make:
        x->values.at[to].length = m->lists.at[s->list + 2];

        return 0;

    case s_offset:
        if (!s->list)
            x->values.at[to].root = rootin (x, s->a);

        return 0;

    case s_ref:
    {
        const place_t *p = m->places.at + s->place;

        /* The same reference again.  */
        if (p->n == 1 && m->projs.at[p->first].kind == p_deref)
        {
            if (m->locals.at[p->local].type == m->locals.at[to].type)
                return opnd (v_copy, addplace (m, p->local));

            sharelength (x, to, opnd (v_copy, addplace (m, p->local)));
        }

        x->values.at[to].place = s->place;

        return 0;
    }

    default:
        return 0;
    }
}

/* Write the value O to PLACE.  */
static void
store (struct finder *x, uint32_t place, opnd_t o)
{
    opnd_t old;

    place = settle (x, place, NULL);

    /* It may be there already.  */
    if ((old = heldin (x, place, false)) && isequal (x->m, old, o))
        return;

    push (&x->list,
          (stmt_t){ .kind = s_use, .pos = x->pos, .dst = place, .a = o });
    forget (x, place);

    if (o)
        hold (x, place, false, o);
}

/* Note what is in the parts of what S makes.  */
static void
holdparts (struct finder *x, const stmt_t *s)
{
    mir_t *m = x->m;
    const typeinfo_t *of = layout (baseof (m->places.at[s->dst].type));
    uint32_t n = m->lists.at[s->list];

    if (of->kind == t_enum)
        hold (x, s->dst, true,
              addbits (m, tagof (baseof (m->places.at[s->dst].type)),
                       itemof (of->numbers, s->op)));

    if ((of->kind != t_struct && of->kind != t_tuple) || n > mostmade)
        return;

    for (uint32_t i = 0; i < n; i++)
    {
        opnd_t o = m->lists.at[s->list + 1 + i];
        type_t t = itemof (of->fields, i);

        if (o && isscalar (t) && layout (t)->size)
            hold (x, addstep (m, s->dst, p_field, i, t), false, o);
    }
}

/* Look at the statement S.  */
static void
look (struct finder *x, stmt_t s)
{
    mir_t *m = x->m;
    uint32_t to = 0, place = 0, l = s.dst ? m->places.at[s.dst].local : 0;
    const constant_t *c;
    opnd_t o, *known;

    x->pos = s.pos;

    if (s.dst && !m->places.at[s.dst].n && m->locals.at[l].isvalue)
        to = l;

    if (s.kind == s_use && to && hasplace (s.a) && !valuein (m, s.a))
    {
        uint32_t was, at = settle (x, indexof (s.a), &was);

        o = readfrom (x, at, was, false, m->locals.at[to].type, to);

        if (valuein (m, o) != to)
            goto known;

        return;
    }

    eachopnd (m, &s, settleopnd, x);

    if (s.kind == s_dead)
    {
        forget (x, s.place);
        push (&x->list, s);

        return;
    }

    if (s.place)
    {
        uint32_t was;

        s.place = settle (x, s.place, &was);

        if (s.kind == s_tag)
        {
            type_t t = m->places.at[s.dst].type;

            o = readfrom (x, s.place, was, true, t, to);

            if (!to)
                store (x, s.dst, o);
            else if (valuein (m, o) != to)
                goto known;

            return;
        }
    }

    /* A number gets into memory by a statement that does nothing else.  */
    if (s.dst && !to)
    {
        type_t t = m->places.at[s.dst].type;

        if (!isscalar (t) || !layout (t)->size)
            s.dst = settle (x, s.dst, NULL);
        else if (s.kind == s_use)
        {
            store (x, s.dst, s.a);

            return;
        }
        else
        {
            place = s.dst;
            to = newvalue (x, t);
            s.dst = addplace (m, to);
        }
    }

    switch (s.kind)
    {
    case s_check:
        c = constantof (m, s.a);

        if (c && c->bits)
            return;
        /* Fall through.  */

    case s_bound:
        if ((known = before (x, &s)))
        {
            if (*known)
                return;

            *known = s.a;
        }
        break;

    case s_call:
    case s_drop:
    case s_atomic:
    case s_asm:
    case s_copy:
        forget (x, 0);
        break;
    }

    if (to)
    {
        if ((o = resultof (x, &s, to)))
            goto known;

        push (&x->list, s);
        o = opnd (v_copy, s.dst);
    }
    else
    {
        push (&x->list, s);

        if (s.dst)
            forget (x, s.dst);

        if (s.kind == s_make && s.dst)
            holdparts (x, &s);

        return;
    }

    if (place)
        store (x, place, o);

    return;

known:
    if (place)
    {
        store (x, place, o);

        return;
    }

    x->values.at[to].same = o;

    /* An index still needs a local for a constant.  */
    if (!valuein (m, o))
        push (&x->list, (stmt_t){ .kind = s_use,
                                  .pos = s.pos,
                                  .dst = addplace (m, to),
                                  .a = o });
}

/* Return the condition O of a branch, or what it is known to be here.  */
static opnd_t
decided (struct finder *x, opnd_t o)
{
    uint32_t l = valuein (x->m, o);

    for (uint32_t i = l ? x->values.at[l].branch : 0; i;
         i = x->branches.at[i - 1].next)
    {
        const struct branch *y = x->branches.at + i - 1;

        if (dominates (x->m, y->to, x->b))
            return addbits (x->m, ty_bool, y->isfirst);
    }

    return o;
}

/* Note where the condition of the block in work is known from here on.  */
static void
decide (struct finder *x)
{
    const mir_t *m = x->m;
    const block_t *b = m->blocks.at + x->b;
    uint32_t l = valuein (m, b->cond);

    for (int way = 0; l && way < 2; way++)
        if (m->blocks.at[b->to[way]].from.n == 1)
        {
            push (&x->branches,
                  (struct branch){ b->to[way], !way, x->values.at[l].branch });
            x->values.at[l].branch = x->branches.n;
        }
}

/* Go through the block in work.  */
static void
through (struct finder *x)
{
    mir_t *m = x->m;
    stmts_t old = m->blocks.at[x->b].stmts;
    opnd_t cond = m->blocks.at[x->b].cond;

    begin (x);
    x->list.n = 0;

    for (uint32_t k = 0; k < old.n; k++)
        if (old.at[k].kind == s_phi)
            push (&x->list, old.at[k]);
        else if (old.at[k].kind != s_none)
            look (x, old.at[k]);

    settleopnd (m, &cond, x);

    if (m->blocks.at[x->b].end == e_if)
        cond = decided (x, cond);

    block_t *b = m->blocks.at + x->b;
    const constant_t *c = b->end == e_if ? constantof (m, cond) : NULL;

    b->cond = cond;

    if (c)
    {
        b->end = e_goto;
        b->to[0] = b->to[!c->bits];
        b->cond = 0;
        x->isnew = true;
    }
    else if (b->end == e_if)
        decide (x);

    /* Others run until a generator goes on.  */
    if (b->end == e_yield)
        x->now.n = 0;

    x->ends[x->b].at = x->now.at;
    x->ends[x->b].n = x->now.n;

    /* The next block gets the memory of the old statements.  */
    b->stmts = x->list;
    x->list = old;
}

void
findvalues (mir_t *m)
{
    struct finder x = { .m = m };

    vecfill (&x.values, m->locals.n);
    x.ends = zeros (m->blocks.n, sizeof *x.ends);

    for (uint32_t l = 1; l < m->locals.n; l++)
        if (m->locals.at[l].isparam && m->locals.at[l].isvalue
            && T (baseof (m->locals.at[l].type))->kind == t_ref)
            x.values.at[l].root = r_param;

    eachblock (n, m)
        eachstmt (s, m->blocks.at + n)
            x.hasraw |= s->kind == s_addr
                        || (s->kind == s_cast
                            && T (baseof (opndtype (m, s->a)))->kind == t_ref
                            && T (baseof (m->places.at[s->dst].type))->kind
                                   == t_ptr);

    eachblock (n, m)
    {
        x.b = n;
        through (&x);
    }

    /* A phi may read what is only found behind it.  */
    eachblock (n, m)
        eachstmt (s, m->blocks.at + n)
        {
            if (s->kind != s_phi)
                break;

            eachopnd (m, s, followopnd, &x);
        }

    done (x.ends);
    mapdrop (&x.first);
    vecdrop (&x.values);
    vecdrop (&x.all);
    vecdrop (&x.branches);
    vecdrop (&x.memory);
    vecdrop (&x.list);

    if (x.isnew)
        flow (m);

    join (m, x.isnew);
}
