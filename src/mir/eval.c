/* eval.c - Runs MIR in the compiler, for constants and macros.

   Part of the Melo project, under the MIT License.
   SPDX-License-Identifier: MIT

   Values lie in memory as they do in the program, so a reference is an address.
   This is safe, as only safe code runs here: all its checks are in the MIR, and
   nothing may go through a pointer.  There are no inputs but the arguments, so
   the result always is the same.  */

#include "mir/run.h"
#include <math.h>

/* What one run may take.  */
#define moststeps 50000000u
#define mostbytes ((size_t)64 << 20)
#define mostcalls 1000

/* What `prepare` makes of a function.  */
struct program
{
    uint32_t *slots, frame;
    char *constants;
    struct ready *blocks;
};

struct running running;

static void call (inst_t i, void *const *args, void *result);

/* Return where the local L is.  */
static char *
local (const struct frame *f, uint32_t l)
{
    return f->at + f->m->program->slots[l];
}

/* Return the address of PLACE without its last LESS steps.  */
static char *
address (const struct frame *f, uint32_t place, uint32_t less)
{
    const place_t *p = f->m->places.at + place;
    type_t t = f->m->locals.at[p->local].type;
    char *at = local (f, p->local);

    for (uint32_t i = 0; i + less < p->n; i++)
    {
        proj_t x = f->m->projs.at[p->first + i];
        const typeinfo_t *y = layout (baseof (t));

        switch (x.kind)
        {
        case p_deref:
            if (y->kind == t_ptr && !f->isglue)
                fail (running.pos,
                      "nothing goes through a pointer while the program "
                      "is compiled");

            at = addressat (at);
            t = y->of;
            break;

        case p_index:
        {
            uint64_t n = readword (local (f, x.a));

            t = y->of;
            at += n * layout (t)->size;
            break;
        }

        default:
            at += itemof (y->places, x.a);
            t = itemof (y->fields, x.a);
        }
    }

    return at;
}

/* Write the value of O to TO.  */
static void
load_ (const struct frame *f, opnd_t o, void *to)
{
    if (!o)
        return;

    if (kindof (o) != v_const)
    {
        uint32_t place = indexof (o);

        memmove (to, address (f, place, 0),
                 layout (f->m->places.at[place].type)->size);

        return;
    }

    const constant_t *c = f->m->constants.at + indexof (o);

    if (c->kind == c_bits || c->kind == c_fn || c->kind == c_table)
        memcpy (to, &c->bits, layout (c->type)->size);
    else if (c->kind == c_blob)
        memcpy (to, blobs.at[c->a].at, blobs.at[c->a].size);
    else
    {
        if (c->kind == c_static && isvariable (c->a))
            fail (running.pos, "`%s` has no value while compiling",
                  declpath (c->a));

        const void *at
            = c->kind == c_text
                  ? (const void *)textof (c->a)
                  : blobs.at[c->kind == c_at ? c->a : valueof (c->a)].at;

        writeaddress (to, at);

        if (c->kind == c_text)
            writeword ((char *)to + target.word, lenof (c->a));
    }
}

/* The addresses of a program with fewer bits than this computer.  */
static vec (uint64_t) fars;
static map_t farat;

uint64_t
readword (const void *at)
{
    uint64_t n = 0;

    if (target.word == 8)
    {
        memcpy (&n, at, 8);

        return n;
    }

    memcpy (&n, at, target.word);

    return n > mostsize ? fars.at[n - mostsize - 1] : n;
}

void
writeword (void *to, uint64_t n)
{
    if (target.word < 8 && n > mostsize)
    {
        uint32_t *i = mapat (&farat, n);

        if (!*i)
        {
            push (&fars, n);
            *i = fars.n;
        }

        n = mostsize + *i;
    }

    if (target.word < 8 && n >> (8 * target.word))
        fail (running.pos, "this takes too much memory while the program is "
                           "compiled");

    memcpy (to, &n, target.word);
}

uwide_t
integer (const struct frame *f, opnd_t o)
{
    type_t t = baseof (opndtype (f->m, o));
    uwide_t v = 0;

    load_ (f, o, &v);

    return T (t)->kind == t_int ? wrap (t, v) : v;
}

uint64_t
word (const struct frame *f, opnd_t o, int i)
{
    char v[16] = { 0 };

    load_ (f, o, v);

    return readword (v + i * target.word);
}

/* Write the value of S, a cast, to TO.  */
static void
convert (const struct frame *f, const stmt_t *s, void *to)
{
    type_t from = baseof (opndtype (f->m, s->a));
    type_t t = baseof (f->m->places.at[s->dst].type);
    const typeinfo_t *a = T (from), *b = T (t);
    f128_t v = 0;

    if (s->op)
    {
        load_ (f, s->a, to);
        return;
    }

    if (a->kind == t_float)
    {
        char bytes[16] = { 0 };

        load_ (f, s->a, bytes);
        eachfloat (from, real x; memcpy (&x, bytes, sizeof x); v = x);
    }

    if (b->kind == t_float)
    {
        if (a->kind != t_float)
        {
            uwide_t x = integer (f, s->a);

            /* Directly, so that it is rounded once.  Only an f16 goes through a
               double, which has all integers that are not too large for it:
               not each system has that conversion.  */
#define toreal(x) (sizeof (real) == 2 ? (real)(double)(x) : (real)(x))
            eachfloat (t,
                       real y = a->issigned ? toreal ((wide_t)x) : toreal (x);
                       memcpy (to, &y, b->bits / 8));
#undef toreal
        }
        else
            eachfloat (t, real y = (real)v; memcpy (to, &y, b->bits / 8));

        return;
    }

    if (a->kind == t_float)
    {
        /* What does not fit becomes the next number that does.  */
        wide_t low = typemin (t), high = typemax (t);
        uwide_t x = v != v              ? 0
                    : v <= (f128_t)low  ? (uwide_t)low
                    : v >= (f128_t)high ? (uwide_t)high
                    : v < 0             ? (uwide_t)(wide_t)v
                                        : (uwide_t)v;

        memcpy (to, &x, layout (t)->size);

        return;
    }

    if (a->kind == t_int || a->kind == t_bool)
    {
        uwide_t x = integer (f, s->a);

        memcpy (to, &x, layout (t)->size);

        return;
    }

    uint64_t at = word (f, s->a, 0);

    if (isfat (t))
        writeword ((char *)to + target.word,
                   isfat (from) ? word (f, s->a, 1) : T (a->of)->value);

    if (T (t)->kind == t_int)
        memcpy (to, &at, layout (t)->size);
    else
        writeword (to, at);
}

/* Write a reference to PLACE to TO.  */
static void
refer (const struct frame *f, uint32_t place, void *to)
{
    uint8_t kind = T (f->m->places.at[place].type)->kind;

    if (isunsized (kind))
    {
        /* It already is behind such a reference.  */
        memmove (to, address (f, place, 1), 2 * target.word);

        return;
    }

    writeaddress (to, address (f, place, 0));
}

/* Write the parts of S to TO.  */
static void
fill (const struct frame *f, const stmt_t *s, char *to)
{
    const uint32_t *list = f->m->lists.at + s->list;
    type_t t = baseof (f->m->places.at[s->dst].type);
    const typeinfo_t *x = layout (t);

    char *all = NULL;

    memset (to, 0, x->size);

    if (x->kind == t_enum)
    {
        all = to;
        to += itemof (x->places, s->op);
        x = layout (itemof (x->fields, s->op));
    }

    for (uint32_t i = 0; i < list[0]; i++)
        load_ (f, list[i + 1],
               to
                   + (isfat (t)            ? target.word * i
                      : x->kind == t_array ? i * layout (x->of)->size
                                           : itemof (x->places, i)));

    /* The tag may be in a field of another variant.  */
    if (all)
        writetag (t, s->op, all);
}

/* Run S, an atomic.  Only one thread is here.  */
static void
swap (const struct frame *f, const stmt_t *s, void *to)
{
    type_t t = baseof (f->m->places.at[s->place].type);
    size_t size = layout (t)->size;
    char *at = address (f, s->place, 0);
    uwide_t old = 0, a = s->a ? integer (f, s->a) : 0, v = a;
    type_t as = T (t)->kind == t_int ? t : ty_u64;

    /* What a static has is only known when the program runs.  */
    if (at < running.stack || at >= running.stack + mostbytes)
        fail (running.pos,
              "a static cannot be used while the program is compiled");

    memcpy (&old, at, size);
    old = wrap (as, old);

    if (to)
        memcpy (to, &old, size);

    bool isless = T (as)->issigned ? (wide_t)old < (wide_t)a : old < a;

    switch (s->op)
    {
    case at_load:
        return;
    case at_add:
        v = old + a;
        break;
    case at_sub:
        v = old - a;
        break;
    case at_and:
        v = old & a;
        break;
    case at_or:
        v = old | a;
        break;
    case at_xor:
        v = old ^ a;
        break;
    case at_min:
        v = isless ? old : a;
        break;
    case at_max:
        v = isless ? a : old;
        break;
    case at_cas:
        v = old == a ? integer (f, s->b) : old;
        break;
    }

    memcpy (at, &v, size);
}

/* Run S.  */
static void
run (const struct frame *f, const stmt_t *s)
{
    const mir_t *m = f->m;
    char *to = s->dst ? address (f, s->dst, 0) : NULL;
    type_t t = s->dst ? baseof (m->places.at[s->dst].type) : 0;

    running.pos = s->pos && !f->isother ? s->pos : running.pos;

    switch (s->kind)
    {
    case s_use:
        load_ (f, s->a, to);
        break;

    case s_bin:
    {
        type_t of = baseof (opndtype (m, s->a));

        if (T (of)->kind == t_float)
        {
            char a[16] = { 0 }, b[16] = { 0 };

            load_ (f, s->a, a);
            load_ (f, s->b, b);
            computefloat ((op_t)s->op, of, a, b, to);
        }
        else
            compute (s,
                     T (of)->kind == t_int    ? of
                     : T (of)->kind == t_bool ? ty_u8
                                              : ty_usize,
                     integer (f, s->a), integer (f, s->b), to);
        break;
    }

    case s_un:
        if (T (t)->kind == t_float)
        {
            char a[16] = { 0 };

            load_ (f, s->a, a);
            eachfloat (t, real x; memcpy (&x, a, sizeof x); x = -x;
                       memcpy (to, &x, T (t)->bits / 8));
        }
        else
        {
            uwide_t a = integer (f, s->a);

            if (s->op == o_neg && s->check == x_checked
                && (wide_t)a == typemin (t))
                stopped (m, s);

            a = wrap (t, s->op == o_neg ? -a : ~a);
            memcpy (to, &a, layout (t)->size);
        }
        break;

    case s_cast:
        convert (f, s, to);
        break;

    case s_ref:
    case s_addr:
        refer (f, s->place, to);
        break;

    case s_len:
        if (T (T (baseof (opndtype (m, s->a)))->of)->kind == t_dyn)
            fail (running.pos, "what is in an object is only known when the "
                               "program runs");

        writeword (to, word (f, s->a, 1));
        break;

    case s_make:
    {
        /* The parts may come from what gets the result.  */
        char parts[layout (t)->size + 16];

        if (layout (t)->size > 1 << 16)
            fill (f, s, to);
        else
        {
            fill (f, s, parts);
            memcpy (to, parts, layout (t)->size);
        }
        break;
    }

    case s_fill:
    {
        uint64_t size = layout (T (t)->of)->size;

        for (uint64_t i = 0; s->a && i < T (t)->value; i++)
            load_ (f, s->a, to + i * size);
        break;
    }

    case s_tag:
    {
        uint32_t tag = readtag (baseof (m->places.at[s->place].type),
                                address (f, s->place, 0));

        memcpy (to, &tag, layout (t)->size);
        break;
    }

    case s_call:
    {
        const uint32_t *list = m->lists.at + s->list;
        void *args[list[0] + 1];
        size_t used = running.used;
        inst_t fn = s->fn;

        if (!fn && s->op)
            fn = itemof (tables.at[word (f, list[1], 1)].all,
                         integer (f, s->a));
        else if (!fn)
            fn = word (f, s->a, 0);

        for (uint32_t i = 0; i < list[0]; i++)
        {
            size_t size = layout (opndtype (m, list[i + 1]))->size;

            args[i] = running.stack + running.used;
            running.used += (size + 15) & ~(size_t)15;

            if (running.used > mostbytes)
                fail (running.pos,
                      "this takes too much memory while the program is "
                      "compiled");

            load_ (f, list[i + 1], args[i]);
        }

        call (fn, args, to);
        running.used = used;
        break;
    }

    case s_math:
    {
        type_t of = baseof (opndtype (m, s->a));

        if (T (of)->kind == t_float)
        {
            char a[16] = { 0 }, b[16] = { 0 };

            load_ (f, s->a, a);

            if (s->b)
                load_ (f, s->b, b);

            computemath (s, of, a, b, to);
        }
        else
        {
            uwide_t v = foldmath ((enum native)s->op, of, integer (f, s->a),
                                  s->b ? integer (f, s->b) : 0);

            memcpy (to, &v, layout (t)->size);
        }
        break;
    }

    case s_does:
        if (s->op == q_trap)
            fail (running.pos, "this is reached while the program is compiled");

        if (s->op >= q_cycles)
            fail (running.pos, "only a program that runs can do this");
        break;

    case s_copy:
        if (s->op)
        {
            memset ((void *)word (f, s->b, 0), (int)integer (f, s->a),
                    word (f, m->lists.at[s->list + 1], 0));
            break;
        }

        memmove ((void *)word (f, s->b, 0), (void *)word (f, s->a, 0),
                 word (f, m->lists.at[s->list + 1], 0)
                     * layout (T (baseof (opndtype (m, s->a)))->of)->size);
        break;

    case s_compare:
    {
        int32_t v
            = memcmp ((void *)word (f, s->a, 0), (void *)word (f, s->b, 0),
                      word (f, m->lists.at[s->list + 1], 0));

        memcpy (to, &v, sizeof v);
        break;
    }

    case s_atomic:
        if (s->op >= at_peek)
            fail (running.pos,
                  "there are no devices while the program is compiled");

        if (s->op != at_fence)
            swap (f, s, to);
        break;

    case s_asm:
        fail (running.pos,
              "assembly does not run while the program is compiled");

    case s_offset:
    {
        uint64_t at = word (f, s->a, 0), n = word (f, s->b, 0);

        at += n
              * layout (T (T (t)->of)->kind == t_slice ? T (T (t)->of)->of
                                                       : T (t)->of)
                    ->size;

        if (s->list)
            writeword (to + target.word,
                       word (f, m->lists.at[s->list + 1], 0) - n);

        writeword (to, at);
        break;
    }

    case s_check:
        if (!integer (f, s->a))
            stopped (m, s);
        break;

    case s_bound:
        if (word (f, s->a, 0) >= word (f, s->b, 0))
            stopped (m, s);
        break;

    case s_drop:
        if (!s->a || integer (f, s->a))
        {
            const char *at = address (f, s->place, 0);
            void *args[] = { &at };

            call (s->fn, args, NULL);
        }
        break;

    case s_tree:
        treeof (f, s, to);
        break;

    case s_quote:
        quoteof (f, s, to);
        break;
    }
}

/* The fast part.  Most statements move or compute numbers of up to 8 bytes.
   Before a function runs for the first time, all that its statements need of
   types and places is found once.  */

/* Where a value is: at AT in the frame or among the constants, or ADD bytes
   behind the address that is there, and then INDEX times STRIDE behind this. */
struct where
{
    uint32_t at, add, index, stride;
    uint8_t isconst, isfar, isindexed;
};

enum
{
    j_slow,
    j_bin,
    j_copy,
    j_bound,
    j_check,
    j_ref,
    j_cast,
    j_quick /* A computation of `quickops` for each width, whose values are all
               in the frame or constants.  */
};

/* The computations that have a code of their own for each width.  */
#define quickops(x)                                                            \
    x (add) x (sub) x (mul) x (and) x (or) x (xor) x (shl) x (shr) x (eq)      \
        x (ne) x (lt) x (le) x (gt) x (ge)

enum
{
#define x(name) q_##name,
    quickops (x)
#undef x
        numquick
};

#define quick(op, width) (j_quick + 8 * (op) + (width))

/* Return which of these OP is, or -1.  */
static int
quickof (op_t op)
{
    switch (op)
    {
    case o_addw:
        return q_add;
    case o_subw:
        return q_sub;
    case o_mulw:
        return q_mul;
#define x(name)                                                                \
    case o_##name:                                                             \
        return q_##name;
        quickops (x)
#undef x
            default : return -1;
    }
}

/* Return whether W is at AT, without any step.  */
static bool
isnear (const struct where *w)
{
    return !w->isfar && !w->isindexed;
}

/* A statement that is ready to run.  */
struct code
{
    struct where a, b, to;
    uint32_t size;
    uint8_t op, check;
    uint8_t kind;
    uint8_t width; /* Of the numbers: the logarithm of their bytes, and 4 if
                      they have a sign.  */
};

/* What a block does: some codes, and the copies for each block before it.  */
struct ready
{
    struct code *codes;
    uint32_t n;
    uint32_t first;    /* Behind the phis.  */
    struct code *phis; /* As many as phis for each block of `from`.  */
    bool istangled;    /* A phi reads what one before it sets.  */
    struct where cond;
};

/* Return the logarithm of the bytes of the number type T, and whether it has a
   sign, or -1 if it is no such type.  */
static int
widthof (type_t t)
{
    const typeinfo_t *x = T (baseof (t));
    uint64_t size = layout (t)->size;

    if ((x->kind != t_int && x->kind != t_bool && x->kind != t_ref
         && x->kind != t_ptr)
        || size > 8)
        return -1;

    return __builtin_ctzll (size) | (x->issigned && x->kind == t_int) << 2;
}

/* Find PLACE of a function whose locals are at SLOTS.  Return false if it has
   more steps than fit.  */
static bool
findplace (const mir_t *m, uint32_t place, bool isglue, struct where *w)
{
    const place_t *p = m->places.at + place;
    type_t t = m->locals.at[p->local].type;

    *w = (struct where){ .at = m->program->slots[p->local] };

    for (uint32_t i = 0; i < p->n; i++)
    {
        proj_t x = m->projs.at[p->first + i];
        const typeinfo_t *y = layout (baseof (t));

        if (x.kind == p_deref)
        {
            if ((y->kind == t_ptr && !isglue) || w->isfar || w->isindexed)
                return false;

            w->isfar = true;
            t = y->of;
        }
        else if (x.kind == p_index)
        {
            if (w->isindexed)
                return false;

            t = y->of;
            w->isindexed = true;
            w->index = m->program->slots[x.a];
            w->stride = layout (t)->size;
        }
        else
        {
            *(w->isfar ? &w->add : &w->at) += itemof (y->places, x.a);
            t = itemof (y->fields, x.a);
        }
    }

    return true;
}

/* Find the operand O in the same way.  A constant goes to the constants.  */
static bool
findopnd (const mir_t *m, opnd_t o, bool isglue, struct where *w)
{
    if (!o)
        return false;

    if (kindof (o) != v_const)
        return findplace (m, indexof (o), isglue, w);

    const constant_t *c = m->constants.at + indexof (o);

    if (c->kind != c_bits)
        return false;

    memcpy (m->program->constants + 16 * indexof (o), &c->bits, 16);
    *w = (struct where){ .at = 16 * indexof (o), .isconst = true };

    return true;
}

/* Return what runs for S.  */
static struct code
decode (const mir_t *m, const stmt_t *s, bool isglue)
{
    struct code c = { .op = s->op, .check = s->check };
    int width;

    switch (s->kind)
    {
    case s_use:
        if (findopnd (m, s->a, isglue, &c.a)
            && findplace (m, s->dst, isglue, &c.to))
        {
            c.kind = j_copy;
            c.size = layout (m->places.at[s->dst].type)->size;
        }
        break;

    case s_bin:
        width = widthof (opndtype (m, s->a));

        if (width >= 0 && findopnd (m, s->a, isglue, &c.a)
            && findopnd (m, s->b, isglue, &c.b)
            && widthof (opndtype (m, s->b)) >= 0
            && layout (opndtype (m, s->b))->size == 1u << (width & 3)
            && findplace (m, s->dst, isglue, &c.to))
        {
            int q = quickof (s->op);
            bool isshift = q == q_shl || q == q_shr;

            c.width = width;
            c.kind = q >= 0 && !(isshift && s->check == x_checked)
                             && isnear (&c.a) && isnear (&c.b) && isnear (&c.to)
                         ? quick (q, width)
                         : j_bin;
        }
        break;

    case s_cast:
    {
        type_t to = m->places.at[s->dst].type;

        width = widthof (opndtype (m, s->a));

        if (width >= 0 && widthof (to) >= 0
            && T (baseof (opndtype (m, s->a)))->kind == t_int
            && T (baseof (to))->kind == t_int
            && findopnd (m, s->a, isglue, &c.a)
            && findplace (m, s->dst, isglue, &c.to))
        {
            c.kind = j_cast;
            c.width = width;
            c.size = layout (to)->size;
        }
        break;
    }

    case s_bound:
        if (findopnd (m, s->a, isglue, &c.a)
            && findopnd (m, s->b, isglue, &c.b))
            c.kind = j_bound;
        break;

    case s_check:
        if (findopnd (m, s->a, isglue, &c.a))
            c.kind = j_check;
        break;

    case s_ref:
    {
        uint8_t kind = T (m->places.at[s->place].type)->kind;

        if (!isunsized (kind) && findplace (m, s->place, isglue, &c.a)
            && findplace (m, s->dst, isglue, &c.to))
            c.kind = j_ref;
        break;
    }
    }

    return c;
}

/* Make function I ready to run.  */
static void
prepare (inst_t i)
{
    mir_t *m = F (i)->mir;
    struct program *p = m->program = take (sizeof *p);
    uint64_t size = 0;
    bool isglue = F (i)->form == i_glue;

    /* So it takes as many steps as when a program is built.  */
    if (options.output == out_none)
        improve (m);

    p->slots = take (m->locals.n * sizeof *p->slots);
    p->constants = take ((size_t)m->constants.n * 16);
    p->blocks = take (m->blocks.n * sizeof *p->blocks);

    for (uint32_t k = 0; k < m->locals.n; k++)
    {
        const typeinfo_t *t = layout (m->locals.at[k].type);

        size = (size + t->align - 1) / t->align * t->align;
        p->slots[k] = size;
        size += t->size;

        if (size > mostbytes)
            fail (running.pos,
                  "a function has too much memory to run while the "
                  "program is compiled");
    }

    p->frame = (size + 63) & ~63u;

    eachblock (number, m)
    {
        const block_t *b = m->blocks.at + number;
        struct ready *r = p->blocks + number;

        r->n = b->stmts.n;
        r->codes = take (r->n * sizeof *r->codes);

        for (uint32_t j = 0; j < r->n; j++)
            if (b->stmts.at[j].kind == s_phi)
                r->first = j + 1;
            else
                r->codes[j] = decode (m, b->stmts.at + j, isglue);

        r->phis = take ((size_t)r->first * b->from.n * sizeof *r->phis);

        for (uint32_t f = 0; f < b->from.n; f++)
            for (uint32_t j = 0; j < r->first; j++)
            {
                const uint32_t *list = m->lists.at + b->stmts.at[j].list;
                struct code *c = r->phis + (size_t)f * r->first + j;
                uint32_t dst = b->stmts.at[j].dst;

                findplace (m, dst, isglue, &c->to);
                c->size = layout (m->places.at[dst].type)->size;

                for (uint32_t x = 1; x < list[0]; x += 2)
                    if (list[x] == b->from.at[f])
                        c->kind = findopnd (m, list[x + 1], isglue, &c->a)
                                      ? j_copy
                                      : j_slow;

                r->istangled |= c->kind != j_copy || !isnear (&c->a);

                for (uint32_t x = 0; x < j; x++)
                    r->istangled
                        |= !c->a.isconst
                           && c->a.at < (c - j + x)->to.at + (c - j + x)->size
                           && (c - j + x)->to.at < c->a.at + c->size;
            }

        if (b->end == e_if && !findopnd (m, b->cond, isglue, &r->cond))
            fail (running.pos, "this cannot run while the program is compiled");
    }
}

/* Return the address of W, whose frame or constants begin at BASE.  */
static inline char *
find (char *const *base, const struct where *w)
{
    char *at = base[w->isconst] + w->at;

    if (w->isfar)
    {
        at = addressat (at) + w->add;
    }

    if (w->isindexed)
    {
        at += readword (base[0] + w->index) * w->stride;
    }

    return at;
}

/* Return the number of WIDTH at AT.  */
static inline wide_t
number (const char *at, uint8_t width)
{
#define as(t)                                                                  \
    ({                                                                         \
        t x;                                                                   \
        memcpy (&x, at, sizeof x);                                             \
        (wide_t) x;                                                            \
    })

    switch (width)
    {
    case 0:
        return as (uint8_t);
    case 1:
        return as (uint16_t);
    case 2:
        return as (uint32_t);
    case 3:
        return as (uint64_t);
    case 4:
        return as (int8_t);
    case 5:
        return as (int16_t);
    case 6:
        return as (int32_t);
    default:
        return as (int64_t);
    }
#undef as
}

/* Copy SIZE bytes, mostly a few.  */
static inline void
move (void *to, const void *from, uint32_t size)
{
    if (size == 8)
        memcpy (to, from, 8);
    else if (size == 4)
        memcpy (to, from, 4);
    else if (size == 1)
        memcpy (to, from, 1);
    else
        memmove (to, from, size);
}

/* Run C, a computation for S.  */
static inline void
runbin (const struct code *c, const stmt_t *s, char *const *base)
{
    wide_t a = number (find (base, &c->a), c->width);
    wide_t b = number (find (base, &c->b), c->width), v;
    char *to = find (base, &c->to);

    switch ((op_t)c->op)
    {
    case o_add:
    case o_addw:
        v = a + b;
        break;
    case o_sub:
    case o_subw:
        v = a - b;
        break;
    case o_mul:
    case o_mulw:
        v = (wide_t)((uwide_t)a * (uwide_t)b);
        break;
    case o_div:
    case o_rem:
        if (!b)
            stopped (NULL, s);

        v = c->op == o_div ? a / b : a % b;
        break;
    case o_and:
        v = a & b;
        break;
    case o_or:
        v = a | b;
        break;
    case o_xor:
        v = a ^ b;
        break;
    case o_shl:
        v = (wide_t)((uwide_t)a << ((unsigned)b & 63));
        break;
    case o_shr:
        v = a >> ((unsigned)b & 63);
        break;
    case o_cmp:
        *to = a < b ? 0 : a == b ? 1 : 2;

        return;
    default:
        *to = c->op == o_eq   ? a == b
              : c->op == o_ne ? a != b
              : c->op == o_lt ? a < b
              : c->op == o_le ? a <= b
              : c->op == o_gt ? a > b
                              : a >= b;

        return;
    }

    move (to, &v, 1u << (c->width & 3));

    if (c->check == x_checked && number (to, c->width) != v)
        stopped (NULL, s);
}

/* Set all phis of block B, which is R and comes from block FROM, at once.  */
static void
arrive (const struct frame *f, const block_t *b, const struct ready *r,
        uint32_t from, char *const *base)
{
    char values[r->first][16];
    uint32_t which = 0;

    while (b->from.at[which] != from)
        which++;

    const struct code *c = r->phis + (size_t)which * r->first;

    if (!r->istangled)
    {
        for (uint32_t i = 0; i < r->first; i++)
            move (find (base, &c[i].to), find (base, &c[i].a), c[i].size);

        return;
    }

    for (uint32_t i = 0; i < r->first; i++)
        if (c[i].kind == j_copy)
            move (values[i], find (base, &c[i].a), c[i].size);
        else
        {
            const uint32_t *list = f->m->lists.at + b->stmts.at[i].list;

            for (uint32_t k = 1; k < list[0]; k += 2)
                if (list[k] == from)
                    load_ (f, list[k + 1], values[i]);
        }

    for (uint32_t i = 0; i < r->first; i++)
        move (find (base, &c[i].to), values[i], c[i].size);
}

/* Run function I.  */
static void
call (inst_t i, void *const *args, void *result)
{
    if (F (i)->isextern)
        fail (running.pos, "`%s` cannot run while the program is compiled",
              F (i)->name);

    if (F (i)->state != st_done)
        ensure (i, st_done);

    mir_t *m = F (i)->mir;

    if (F (i)->state != st_done)
        fail (running.pos, "a constant needs itself");

    if (!m->program)
        prepare (i);

    const struct program *p = m->program;
    size_t used = running.used;
    struct frame f
        = { m, running.stack + ((running.used + 63) & ~(size_t)63),
            F (i)->form == i_glue, F (i)->decl && !isours (F (i)->decl) };
    char *const base[2] = { f.at, p->constants };

    running.used = f.at - running.stack + p->frame;

    if (running.used > mostbytes || ++running.calls > mostcalls)
        fail (running.pos,
              "too many functions call one another while the program is "
              "compiled");

    memset (f.at, 0, p->frame);

    for (uint32_t k = 0; k < countof (F (i)->params); k++)
        memcpy (local (&f, k + 1), args[k],
                T (itemof (F (i)->params, k))->size);

    for (uint32_t b = 1, from = 0;;)
    {
        const block_t *x = m->blocks.at + b;
        const struct ready *r = p->blocks + b;

        if (r->first)
            arrive (&f, x, r, from, base);

        running.steps += r->n + 1;

        if (running.steps > moststeps)
            fail (x->stmts.n && x->stmts.at[0].pos ? x->stmts.at[0].pos
                                                   : running.pos,
                  "this takes too many steps while the program is compiled");

        for (uint32_t k = r->first; k < r->n; k++)
        {
            const struct code *c = r->codes + k;

            switch (c->kind)
            {
            case j_slow:
                run (&f, x->stmts.at + k);
                break;

            case j_bin:
                runbin (c, x->stmts.at + k, base);
                break;

            case j_copy:
                move (find (base, &c->to), find (base, &c->a), c->size);
                break;

            case j_bound:
                if (readword (find (base, &c->a))
                    >= readword (find (base, &c->b)))
                    stopped (m, x->stmts.at + k);
                break;

            case j_check:
                if (!*find (base, &c->a))
                    stopped (m, x->stmts.at + k);
                break;

            case j_ref:
                writeaddress (find (base, &c->to), find (base, &c->a));
                break;

            case j_cast:
            {
                int64_t v = (int64_t)number (find (base, &c->a), c->width);

                move (find (base, &c->to), &v, c->size);
                break;
            }

/* One for each width, with the type and the largest one of its sign.  */
#define widths(x, op)                                                          \
    x (op, 0, uint8_t, uint64_t) x (op, 1, uint16_t, uint64_t)                 \
        x (op, 2, uint32_t, uint64_t) x (op, 3, uint64_t, uint64_t)            \
            x (op, 4, int8_t, int64_t) x (op, 5, int16_t, int64_t)             \
                x (op, 6, int32_t, int64_t) x (op, 7, int64_t, int64_t)

/* Set V to what A and B give, two numbers of the type T.  */
#define compute(op, width, t, big, ...)                                        \
    case quick (q_##op, width):                                                \
    {                                                                          \
        t a, b, v;                                                             \
                                                                               \
        memcpy (&a, base[c->a.isconst] + c->a.at, sizeof a);                   \
        memcpy (&b, base[c->b.isconst] + c->b.at, sizeof b);                   \
        __VA_ARGS__;                                                           \
        memcpy (base[0] + c->to.at, &v, sizeof v);                             \
        break;                                                                 \
    }

#define checked(op, width, t, big)                                             \
    compute (op, width, t, big,                                                \
             if (__builtin_##op##_overflow (a, b, &v)                          \
                 && c->check == x_checked) stopped (m, x->stmts.at + k))

#define bitwise(op, width, t, big, sign)                                       \
    compute (op, width, t, big, v = a sign b)
#define ands(op, width, t, big) bitwise (op, width, t, big, &)
#define ors(op, width, t, big) bitwise (op, width, t, big, |)
#define xors(op, width, t, big) bitwise (op, width, t, big, ^)

#define shifts(op, width, t, big)                                              \
    compute (op, width, t, big,                                                \
             v = q_##op == q_shl ? (t)((uint64_t)a << (b & 63))                \
                                 : (t)((big)a >> (b & 63)))

#define compares(op, width, t, big, sign)                                      \
    case quick (q_##op, width):                                                \
    {                                                                          \
        t a, b;                                                                \
                                                                               \
        memcpy (&a, base[c->a.isconst] + c->a.at, sizeof a);                   \
        memcpy (&b, base[c->b.isconst] + c->b.at, sizeof b);                   \
        base[0][c->to.at] = a sign b;                                          \
        break;                                                                 \
    }
#define eqs(op, width, t, big) compares (op, width, t, big, ==)
#define nes(op, width, t, big) compares (op, width, t, big, !=)
#define lts(op, width, t, big) compares (op, width, t, big, <)
#define les(op, width, t, big) compares (op, width, t, big, <=)
#define gts(op, width, t, big) compares (op, width, t, big, >)
#define ges(op, width, t, big) compares (op, width, t, big, >=)

                widths (checked, add) widths (checked, sub)
                    widths (checked, mul) widths (ands, and) widths (ors, or)
                        widths (xors, xor) widths (shifts, shl)
                            widths (shifts, shr) widths (eqs, eq)
                                widths (nes, ne) widths (lts, lt)
                                    widths (les, le) widths (gts, gt)
                                        widths (ges, ge)
            }
        }

        if (x->end == e_return && x->cond && result)
        {
            load_ (&f, x->cond, result);
            result = NULL;
        }

        if (x->end != e_goto && x->end != e_if)
            break;

        from = b;
        b = x->to[x->end == e_if && !*find (base, &r->cond)];
    }

    if (result)
        memcpy (result, f.at + p->slots[0], T (F (i)->result)->size);

    running.used = used;
    running.calls--;
}

void
evaluate (inst_t i, void *const *args, void *result, uint32_t pos)
{
    /* The last function may begin just before the end of what is allowed.  */
    if (!running.stack)
        running.stack = room (2 * mostbytes + 4096);

    /* An error leaves these behind, so each run has its own.  */
    size_t used = running.used;
    uint32_t steps = running.steps, calls = running.calls, before = running.pos;
    trap_t t;

    running.pos = pos;

    if (!used)
        running.steps = 0;

    if (!trapped (&t))
    {
        untrap (&t);
        running.used = used;
        running.steps = steps;
        running.calls = calls;
        running.pos = before;
        leave ();
    }

    call (i, args, result);
    untrap (&t);
    running.pos = before;

    if (!used)
        running.steps = steps;
}
