/* move.c - Builds values where they are needed.

   Part of the LEM project, under the MIT License.
   SPDX-License-Identifier: MIT

   A struct is first made in a place of its own, and then moved: into a
   variable, a field, or the result.  Here such a place becomes the one that the
   value goes to, so nothing is left to move.  LLVM can do this only for some of
   them, and not at all in builds without its passes.

   Two locals can share their memory if neither gets a value while that of the
   other is still needed.  Whoever has an address is needed until it is moved or
   ends, as nobody follows the address here.  */

#include "lem.h"
#include <string.h>

/* More locals than this are not looked at, in one function.  */
#define mostwatched 512

struct mover
{
    mir_t *m;
    uint32_t *number; /* Of each local that is watched, plus 1.  */
    nums_t all;       /* These locals.  */
    uint32_t width;
    uint64_t *set, *live; /* For each block: which have a value at its start,
                             and which are read later.  */
    uint64_t *bad;        /* Pairs that cannot share their memory.  */

    /* What the statement that is looked at reads, and how often.  */
    uint64_t *reads, *twice;
};

/* A way that a value takes.  */
struct way
{
    uint32_t block, stmt;
    uint32_t from; /* The local that it leaves.  */
    uint32_t to;   /* The place that gets it.  */
};

typedef vec (struct way) ways_t;

/* What shares the memory of a local: another one, and where in it that is.  */
struct member
{
    uint32_t local, root, place;
};

#define has(set, i) ((set)[(i) / 64] >> ((i) % 64) & 1)
#define put1(set, i) ((set)[(i) / 64] |= UINT64_C (1) << ((i) % 64))
#define drop1(set, i) ((set)[(i) / 64] &= ~(UINT64_C (1) << ((i) % 64)))

/* Return the number of the local that PLACE is a part of, plus 1, or 0 if it is
   not watched.  */
static uint32_t
watched (const struct mover *x, uint32_t place)
{
    return place ? x->number[x->m->places.at[place].local] : 0;
}

/* Return whether PLACE is behind a reference or a pointer.  */
static bool
isfar (const mir_t *m, uint32_t place)
{
    const place_t *p = m->places.at + place;

    for (uint32_t i = 0; i < p->n; i++)
        if (m->projs.at[p->first + i].kind == p_deref)
            return true;

    return false;
}

static void
readopnd (mir_t *m, opnd_t *o, void *data)
{
    struct mover *x = data;
    uint32_t n = kindof (*o) == v_copy || kindof (*o) == v_move
                     ? watched (x, indexof (*o))
                     : 0;

    (void)m;

    if (!n)
        return;

    if (has (x->reads, n - 1))
        put1 (x->twice, n - 1);

    put1 (x->reads, n - 1);
}

/* Find what S reads.  */
static void
readsof (struct mover *x, stmt_t *s)
{
    uint32_t n;

    memset (x->reads, 0, x->width * sizeof *x->reads);
    memset (x->twice, 0, x->width * sizeof *x->twice);
    eachopnd (x->m, s, readopnd, x);

    if (s->kind != s_dead && (n = watched (x, s->place)))
        put1 (x->reads, n - 1);

    /* The way to what gets the value.  */
    if ((n = watched (x, s->dst)) && isfar (x->m, s->dst))
        put1 (x->reads, n - 1);
}

/* Return the local that S writes to, plus 1, or 0.  */
static uint32_t
written (const struct mover *x, const stmt_t *s)
{
    return s->dst && !isfar (x->m, s->dst) ? watched (x, s->dst) : 0;
}

struct ending
{
    const struct mover *x;
    uint64_t *set;
};

/* What is moved as a whole has no value any more.  */
static void
endopnd (mir_t *m, opnd_t *o, void *data)
{
    struct ending *e = data;
    uint32_t n = kindof (*o) == v_move && !m->places.at[indexof (*o)].n
                     ? watched (e->x, indexof (*o))
                     : 0;

    if (n)
        drop1 (e->set, n - 1);
}

/* Change SET, those with a value, to what it is after S.  */
static void
forward (const struct mover *x, stmt_t *s, uint64_t *set)
{
    struct ending e = { x, set };
    uint32_t n = watched (x, s->place);

    eachopnd (x->m, s, endopnd, &e);

    if (n && (s->kind == s_dead || s->kind == s_drop)
        && !x->m->places.at[s->place].n)
        drop1 (set, n - 1);
    else if (n && (s->kind == s_ref || s->kind == s_addr)
             && !isfar (x->m, s->place))
        put1 (set, n - 1);

    if ((n = written (x, s)))
        put1 (set, n - 1);
}

/* Change LIVE, those that are read later, to what it is before S.  */
static void
backward (struct mover *x, stmt_t *s, uint64_t *live)
{
    uint32_t n = written (x, s);

    if (n && !x->m->places.at[s->dst].n)
        drop1 (live, n - 1);

    readsof (x, s);

    for (uint32_t i = 0; i < x->width; i++)
        live[i] |= x->reads[i];
}

/* Set LIVE to those that are read after the block B.  */
static void
liveafter (struct mover *x, const block_t *b, uint64_t *live)
{
    opnd_t cond = b->cond;

    memset (live, 0, x->width * sizeof *live);

    for (uint32_t i = 0; i < waysof (b); i++)
        for (uint32_t k = 0; k < x->width; k++)
            live[k] |= x->live[(size_t)b->to[i] * x->width + k];

    memset (x->reads, 0, x->width * sizeof *x->reads);
    readopnd (x->m, &cond, x);

    for (uint32_t k = 0; k < x->width; k++)
        live[k] |= x->reads[k];

    if (b->end == e_return && x->number[0])
        put1 (live, x->number[0] - 1);
}

/* Find what has a value, and what is read later, for all blocks.  */
static void
spread (struct mover *x)
{
    mir_t *m = x->m;
    uint32_t w = x->width;
    uint64_t now[w];

    for (bool isnew = true; isnew;)
    {
        isnew = false;

        eachblock (n, m)
        {
            block_t *b = m->blocks.at + n;

            memcpy (now, x->set + (size_t)n * w, sizeof now);

            eachstmt (s, b)
                forward (x, s, now);

            for (uint32_t i = 0; i < waysof (b); i++)
                for (uint32_t k = 0; k < w; k++)
                {
                    uint64_t *to = x->set + (size_t)b->to[i] * w + k;

                    isnew |= (now[k] & ~*to) != 0;
                    *to |= now[k];
                }
        }
    }

    for (bool isnew = true; isnew;)
    {
        isnew = false;

        for (uint32_t i = m->order.n; i-- > 0;)
        {
            uint32_t n = m->order.at[i];
            block_t *b = m->blocks.at + n;

            liveafter (x, b, now);

            for (uint32_t k = b->stmts.n; k-- > 0;)
                backward (x, b->stmts.at + k, now);

            for (uint32_t k = 0; k < w; k++)
            {
                uint64_t *to = x->live + (size_t)n * w + k;

                isnew |= (now[k] & ~*to) != 0;
                *to |= now[k];
            }
        }
    }
}

struct last
{
    struct mover *x;
    const uint64_t *left; /* Who is still needed after the statement.  */
};

/* The last use of a value is no copy, so its function gets the value itself. */
static void
lastuse (mir_t *m, opnd_t *o, void *data)
{
    struct last *l = data;
    uint32_t n = kindof (*o) == v_copy && !m->places.at[indexof (*o)].n
                     ? watched (l->x, indexof (*o))
                     : 0;

    if (n && !has (l->left, n - 1) && !has (l->x->twice, n - 1))
        *o = opnd (v_move, indexof (*o));
}

/* Find the pairs that need their memory at the same time.  A value may be moved
   along one of WAYS to memory that it is in already.  */
static void
conflicts (struct mover *x, const ways_t *ways)
{
    mir_t *m = x->m;
    uint32_t w = x->width;
    uint64_t set[w], left[w], borrowed[w], moved[w];
    uint32_t next = 0;

    memset (borrowed, 0, sizeof borrowed);

    for (uint32_t i = 0; i < x->all.n; i++)
        if (m->locals.at[x->all.at[i]].isborrowed)
            put1 (borrowed, i);

    eachblock (n, m)
    {
        block_t *b = m->blocks.at + n;
        uint64_t *after = zeros ((size_t)b->stmts.n * w, sizeof *after);

        liveafter (x, b, left);

        for (uint32_t k = b->stmts.n; k-- > 0;)
        {
            memcpy (after + (size_t)k * w, left, sizeof left);
            backward (x, b->stmts.at + k, left);
        }

        memcpy (set, x->set + (size_t)n * w, sizeof set);

        for (uint32_t k = 0; k < b->stmts.n; k++)
        {
            stmt_t *s = b->stmts.at + k;
            uint32_t to = written (x, s);

            memset (moved, 0, sizeof moved);

            for (; next < ways->n && ways->at[next].block == n
                   && ways->at[next].stmt == k;
                 next++)
                if (x->number[ways->at[next].from])
                    put1 (moved, x->number[ways->at[next].from] - 1);

            /* Who has an address may get its value through that.  */
            if (!to && (s->kind == s_ref || s->kind == s_addr)
                && !isfar (m, s->place))
                to = watched (x, s->place);

            forward (x, s, set);

            for (uint32_t i = 0; i < w; i++)
                left[i] = set[i] & (after[(size_t)k * w + i] | borrowed[i]);

            if (!to && s->kind != s_call)
                continue;

            readsof (x, s);

            if (s->kind == s_call)
                eachopnd (m, s, lastuse, &(struct last){ x, left });

            if (!to)
                continue;

            for (uint32_t i = 0; i < x->all.n; i++)
            {
                if (i == to - 1)
                    continue;

                bool isread = has (x->reads, i)
                              && (has (x->twice, i) || !has (moved, i));

                if (!has (left, i) && !isread)
                    continue;

                put1 (x->bad + (size_t)i * w, to - 1);
                put1 (x->bad + (size_t)(to - 1) * w, i);
            }
        }

        done (after);
    }
}

/* Return whether PLACE is in the memory of its local itself, by fields only,
   and as well aligned as elsewhere.  */
static bool
isplain (const mir_t *m, uint32_t place)
{
    const place_t *p = m->places.at + place;
    type_t t = m->locals.at[p->local].type;

    for (uint32_t i = 0; i < p->n; i++)
    {
        proj_t y = m->projs.at[p->first + i];

        if ((y.kind != p_field && y.kind != p_variant)
            || layout (baseof (t))->ispacked)
            return false;

        t = steptype (t, y);
    }

    return !layout (baseof (t))->ispacked;
}

/* Return whether A and B, two places of one local, have memory in common.  */
static bool
overlap (const mir_t *m, uint32_t a, uint32_t b)
{
    const place_t *x = m->places.at + a, *y = m->places.at + b;

    for (uint32_t i = 0; i < x->n && i < y->n; i++)
    {
        proj_t p = m->projs.at[x->first + i], q = m->projs.at[y->first + i];

        if (p.kind == p_field && q.kind == p_field && p.a != q.a)
            return false;

        if (p.kind != q.kind || p.a != q.a)
            return true;
    }

    return true;
}

/* Return whether A and B are the same place.  */
static bool
issame (const mir_t *m, uint32_t a, uint32_t b)
{
    const place_t *x = m->places.at + a, *y = m->places.at + b;

    return x->local == y->local && x->n == y->n
           && (!x->n
               || !memcmp (m->projs.at + x->first, m->projs.at + y->first,
                           x->n * sizeof *m->projs.at));
}

/* Return PLACE with the steps of MORE behind its own.  */
static uint32_t
joined (mir_t *m, uint32_t place, uint32_t more)
{
    place_t a = m->places.at[place], b = m->places.at[more];

    if (!b.n)
        return place;

    uint32_t first = m->projs.n;

    for (uint32_t i = 0; i < a.n + b.n; i++)
    {
        proj_t p = m->projs.at[i < a.n ? a.first + i : b.first + i - a.n];

        push (&m->projs, p);
    }

    push (&m->places, (place_t){ a.local, b.type, first, a.n + b.n });

    return m->places.n - 1;
}

/* Return whether the local L can leave its memory.  */
static bool
isfree (const mir_t *m, uint32_t l)
{
    const local_t *x = m->locals.at + l;

    return l && !x->isparam && !(options.isdebug && x->name);
}

/* Return whether O is the value of a local that a way can begin with.  */
static uint32_t
starts (const mir_t *m, opnd_t o)
{
    if (kindof (o) != v_copy && kindof (o) != v_move)
        return 0;

    const place_t *p = m->places.at + indexof (o);

    return !p->n && isfree (m, p->local) && !isscalar (p->type)
                   && layout (baseof (p->type))->size
               ? p->local
               : 0;
}

/* Find all ways.  */
static void
findways (mir_t *m, ways_t *ways)
{
    eachblock (n, m)
    {
        const block_t *b = m->blocks.at + n;

        for (uint32_t k = 0; k < b->stmts.n; k++)
        {
            stmt_t s = b->stmts.at[k];
            uint32_t from;

            if ((s.kind != s_use && s.kind != s_make) || !s.dst
                || m->locals.at[m->places.at[s.dst].local].isparam
                || !isplain (m, s.dst))
                continue;

            if (s.kind == s_use)
            {
                if ((from = starts (m, s.a))
                    && from != m->places.at[s.dst].local
                    && baseof (m->places.at[s.dst].type)
                           == baseof (m->locals.at[from].type))
                    push (ways, (struct way){ n, k, from, s.dst });

                continue;
            }

            type_t t = baseof (m->places.at[s.dst].type);
            uint8_t kind = T (t)->kind;

            if (kind != t_struct && kind != t_tuple && kind != t_enum)
                continue;

            for (uint32_t i = 0; i < m->lists.at[s.list]; i++)
            {
                if (!(from = starts (m, m->lists.at[s.list + 1 + i]))
                    || from == m->places.at[s.dst].local)
                    continue;

                uint32_t to = s.dst;
                type_t part = t;

                if (kind == t_enum)
                {
                    part = itemof (layout (t)->fields, s.op);
                    to = addstep (m, to, p_variant, s.op, part);
                }

                type_t of = steptype (part, (proj_t){ p_field, i });

                to = addstep (m, to, p_field, i, of);

                if (baseof (of) == baseof (m->locals.at[from].type))
                    push (ways, (struct way){ n, k, from, to });
            }
        }
    }
}

/* Watch the local L.  */
static void
watch (struct mover *x, uint32_t l)
{
    if (x->number[l] || x->all.n >= mostwatched)
        return;

    push (&x->all, l);
    x->number[l] = x->all.n;
}

/* Watch large values that functions get.  */
static void
watchargs (struct mover *x)
{
    mir_t *m = x->m;

    eachblock (n, m)
    {
        const block_t *b = m->blocks.at + n;

        eachstmt (s, b)
        {
            for (uint32_t i = 1; s->kind == s_call && i <= m->lists.at[s->list];
                 i++)
            {
                opnd_t o = m->lists.at[s->list + i];

                if (kindof (o) == v_copy && !m->places.at[indexof (o)].n
                    && layout (baseof (m->places.at[indexof (o)].type))->size
                           > 2u * target.word)
                    watch (x, m->places.at[indexof (o)].local);
            }
        }
    }
}

void
places (mir_t *m)
{
    ways_t ways = { 0 };
    struct mover x = { .m = m };

    /* The locals of a generator become parts of it.  */
    eachblock (n, m)
        if (m->blocks.at[n].end == e_yield)
            return;

    findways (m, &ways);
    x.number = zeros (m->locals.n, sizeof *x.number);

    for (uint32_t i = 0; i < ways.n; i++)
    {
        watch (&x, ways.at[i].from);
        watch (&x, m->places.at[ways.at[i].to].local);
    }

    watchargs (&x);

    if (!x.all.n)
    {
        vecdrop (&ways);
        done (x.number);
        return;
    }

    uint32_t w = x.width = x.all.n / 64 + 1;

    x.set = zeros ((size_t)w * m->blocks.n, sizeof *x.set);
    x.live = zeros ((size_t)w * m->blocks.n, sizeof *x.live);
    x.bad = zeros ((size_t)w * x.all.n, sizeof *x.bad);
    x.reads = zeros (w, sizeof *x.reads);
    x.twice = zeros (w, sizeof *x.twice);

    for (uint32_t i = 0; i < x.all.n; i++)
        if (m->locals.at[x.all.at[i]].isparam)
            put1 (x.set + w, i);

    spread (&x);
    conflicts (&x, &ways);

    /* Each local has a member for itself at first, in the order of ALL.  */
    vec (struct member) members = { 0 };

    for (uint32_t i = 0; i < x.all.n; i++)
        push (&members, (struct member){ x.all.at[i], x.all.at[i],
                                         addplace (m, x.all.at[i]) });

    bool isnew = false;

    for (uint32_t i = 0; i < ways.n; i++)
    {
        uint32_t from = x.number[ways.at[i].from];
        uint32_t to = x.number[m->places.at[ways.at[i].to].local];

        if (!from || !to || members.at[from - 1].root != ways.at[i].from)
            continue;

        uint32_t root = members.at[to - 1].root;
        uint32_t place = joined (m, members.at[to - 1].place, ways.at[i].to);
        bool good = root != ways.at[i].from;

        /* Whoever is in the one must get along with those of the other.  */
        for (uint32_t a = 0; good && a < members.n; a++)
        {
            if (members.at[a].root != ways.at[i].from)
                continue;

            uint32_t at = joined (m, place, members.at[a].place);

            for (uint32_t b = 0; good && b < members.n; b++)
                good = members.at[b].root != root
                       || !has (x.bad + (size_t)a * w, b)
                       || !overlap (m, at, members.at[b].place);
        }

        if (!good)
            continue;

        uint32_t count = members.n;

        for (uint32_t a = 0; a < count; a++)
        {
            struct member old = members.at[a];

            push (&members, old);

            if (old.root != ways.at[i].from)
                continue;

            members.at[a].place = joined (m, place, old.place);
            members.at[a].root = root;
        }

        /* Each way between two of them has to lead to where the value is.  */
        for (uint32_t k = 0; good && k < ways.n; k++)
        {
            uint32_t a = x.number[ways.at[k].from];
            uint32_t b = x.number[m->places.at[ways.at[k].to].local];

            if (!a || !b || members.at[a - 1].root != root
                || members.at[b - 1].root != root)
                continue;

            good = issame (m, members.at[a - 1].place,
                           joined (m, members.at[b - 1].place, ways.at[k].to));
        }

        for (uint32_t a = 0; !good && a < count; a++)
            members.at[a] = members.at[count + a];

        members.n = count;

        if (!good)
            continue;

        m->locals.at[root].isborrowed
            |= m->locals.at[ways.at[i].from].isborrowed;
        isnew = true;
    }

    /* Give all places their new local.  */
    for (uint32_t i = 1, n = m->places.n; isnew && i < n; i++)
    {
        uint32_t k = x.number[m->places.at[i].local];

        if (!k || members.at[k - 1].root == members.at[k - 1].local)
            continue;

        uint32_t to = joined (m, members.at[k - 1].place, i);
        place_t p = m->places.at[to];

        p.type = m->places.at[i].type;
        m->places.at[i] = p;
    }

    /* What moves to itself, and the ends of those that are gone.  */
    eachblock (n, m)
    {
        block_t *b = m->blocks.at + n;

        eachstmt (s, b)
        {
            if (s->kind == s_dead && watched (&x, s->place))
                s->kind = s_none;
            else if (isnew && s->kind == s_use && kindof (s->a) != v_const
                     && issame (m, s->dst, indexof (s->a)))
                s->kind = s_none;
        }
    }

    vecdrop (&members);
    vecdrop (&ways);
    vecdrop (&x.all);
    done (x.number);
    done (x.set);
    done (x.live);
    done (x.bad);
    done (x.reads);
    done (x.twice);
}
