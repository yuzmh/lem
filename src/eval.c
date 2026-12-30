/* eval.c - Runs MIR in the compiler, for constants and macros.

   Part of the LEM project, under the MIT License.
   SPDX-License-Identifier: MIT

   Values lie in memory as they do in the program, so a reference is an address.
   This is safe, as only safe code runs here: all its checks are in the MIR, and
   nothing may go through a pointer.  There are no inputs but the arguments, so
   the result always is the same.  */

#define _GNU_SOURCE
#include "lem.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

/* What one run may take.  */
#define moststeps 50000000u
#define mostbytes ((size_t)64 << 20)
#define mostcalls 1000

static struct
{
    char *stack;
    size_t used;
    uint32_t steps, calls;
    uint32_t pos;  /* The statement that runs.  */
    uint32_t mark; /* The expansion that quotations are for.  */
} e;

/* A function that runs.  */
struct frame
{
    const mir_t *m;
    char *at;
    bool isglue;
};

static void call (inst_t i, void *const *args, void *result);

/* Return where the local L is.  */
static char *
local (const struct frame *f, uint32_t l)
{
    return f->at + f->m->slots[l];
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
                fail (e.pos, "nothing goes through a pointer while the program "
                             "is compiled");

            memcpy (&at, at, sizeof at);
            t = y->of;
            break;

        case p_index:
        {
            uint64_t n;

            memcpy (&n, local (f, x.a), sizeof n);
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

    if (c->kind == c_bits)
        memcpy (to, &c->bits, layout (c->type)->size);
    else if (c->kind == c_blob)
        memcpy (to, blobs.at[c->a].at, blobs.at[c->a].size);
    else
    {
        const void *at = c->kind == c_text ? (const void *)textof (c->a)
                                           : blobs.at[valueof (c->a)].at;
        uint64_t n = lenof (c->kind == c_text ? c->a : 0);

        memcpy (to, &at, sizeof at);

        if (c->kind == c_text)
            memcpy ((char *)to + 8, &n, sizeof n);
    }
}

/* Return the integer or the bool O.  */
static uwide_t
integer (const struct frame *f, opnd_t o)
{
    type_t t = baseof (opndtype (f->m, o));
    uwide_t v = 0;

    load_ (f, o, &v);

    return T (t)->kind == t_int ? wrap (t, v) : v;
}

/* Return O, which has 8 bytes or more.  */
static uint64_t
word (const struct frame *f, opnd_t o, int i)
{
    uint64_t v[2] = { 0, 0 };

    load_ (f, o, v);

    return v[i];
}

/* Fail as the program would.  */
static void
stopped (const stmt_t *s)
{
    fail (s->pos, "%s while the program is compiled", reasons[s->why]);
}

/* Write A op B, two integers of the type T, to TO.  */
static void
compute (const stmt_t *s, type_t t, uwide_t a, uwide_t b, void *to)
{
    bool issigned = T (t)->issigned, isover = false;
    wide_t x = a, y = b;
    uwide_t v = 0;
    int order = issigned ? (x > y) - (x < y) : (a > b) - (a < b);
    op_t op = (op_t)s->op;

    switch (op)
    {
    case o_add:
    case o_addw:
        isover = issigned ? __builtin_add_overflow (x, y, &x)
                          : __builtin_add_overflow (a, b, &v);
        v = a + b;
        break;
    case o_sub:
    case o_subw:
        isover = issigned ? __builtin_sub_overflow (x, y, &x)
                          : __builtin_sub_overflow (a, b, &v);
        v = a - b;
        break;
    case o_mul:
    case o_mulw:
        isover = issigned ? __builtin_mul_overflow (x, y, &x)
                          : __builtin_mul_overflow (a, b, &v);
        v = a * b;
        break;
    case o_div:
    case o_rem:
        if (issigned && y == -1)
        {
            isover = x == typemin (t);
            v = op == o_div ? -a : 0;
        }
        else
            v = issigned      ? (uwide_t)(op == o_div ? x / y : x % y)
                : op == o_div ? a / b
                              : a % b;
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
        v = a << (unsigned)b;
        break;
    case o_shr:
        v = issigned ? (uwide_t)(x >> (unsigned)b) : a >> (unsigned)b;
        break;
    default:
        v = op == o_eq   ? order == 0
            : op == o_ne ? order != 0
            : op == o_lt ? order < 0
            : op == o_le ? order <= 0
            : op == o_gt ? order > 0
                         : order >= 0;
        memcpy (to, &v, 1);

        return;
    }

    if (s->check == x_checked && (isover || wrap (t, v) != v))
        stopped (s);

    v = wrap (t, v);
    memcpy (to, &v, layout (t)->size);
}

/* Run what follows for the type N of a float called REAL.  */
#define eachfloat(t, ...)                                                      \
    switch (t)                                                                 \
    {                                                                          \
    case ty_f16:                                                               \
    {                                                                          \
        typedef _Float16 real;                                                 \
        __VA_ARGS__;                                                           \
        break;                                                                 \
    }                                                                          \
    case ty_f32:                                                               \
    {                                                                          \
        typedef float real;                                                    \
        __VA_ARGS__;                                                           \
        break;                                                                 \
    }                                                                          \
    case ty_f64:                                                               \
    {                                                                          \
        typedef double real;                                                   \
        __VA_ARGS__;                                                           \
        break;                                                                 \
    }                                                                          \
    case ty_f80:                                                               \
    {                                                                          \
        typedef long double real;                                              \
        __VA_ARGS__;                                                           \
        break;                                                                 \
    }                                                                          \
    case ty_f128:                                                              \
    {                                                                          \
        typedef _Float128 real;                                                \
        __VA_ARGS__;                                                           \
        break;                                                                 \
    }                                                                          \
    }

/* Return the rest of X / Y, with the sign of X.  */
static _Float128
rest (_Float128 x, _Float128 y)
{
    return fmodf128 (x, y);
}

/* Write A op B, two floats of the type T, to TO.  */
static void
computefloat (op_t op, type_t t, const void *a, const void *b, void *to)
{
    bool is = false;

    eachfloat (
        t, real x; real y; memcpy (&x, a, sizeof x); memcpy (&y, b, sizeof y);

        if (op <= o_rem) {
            real v = op == o_add   ? x + y
                     : op == o_sub ? x - y
                     : op == o_mul ? x * y
                     : op == o_div ? x / y
                                   : (real)rest (x, y);

            memcpy (to, &v, T (t)->bits / 8);
            return;
        }

        is = op == o_eq   ? x == y
             : op == o_ne ? x != y
             : op == o_lt ? x < y
             : op == o_le ? x <= y
             : op == o_gt ? x > y
                          : x >= y);
    memcpy (to, &is, 1);
}

/* Write the value of S, a cast, to TO.  */
static void
convert (const struct frame *f, const stmt_t *s, void *to)
{
    type_t from = baseof (opndtype (f->m, s->a));
    type_t t = baseof (f->m->places.at[s->dst].type);
    const typeinfo_t *a = T (from), *b = T (t);
    _Float128 v = 0;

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

            /* Directly, so that it is rounded once.  */
            eachfloat (t, real y = a->issigned ? (real)(wide_t)x : (real)x;
                       memcpy (to, &y, b->bits / 8));
        }
        else
            eachfloat (t, real y = (real)v; memcpy (to, &y, b->bits / 8));

        return;
    }

    if (a->kind == t_float)
    {
        /* What does not fit becomes the next number that does.  */
        wide_t low = typemin (t), high = typemax (t);
        uwide_t x = v != v                 ? 0
                    : v <= (_Float128)low  ? (uwide_t)low
                    : v >= (_Float128)high ? (uwide_t)high
                    : v < 0                ? (uwide_t)(wide_t)v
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

    uint64_t x[2] = { word (f, s->a, 0), 0 };

    if (isfat (t))
        x[1] = T (a->of)->value;

    memcpy (to, x, layout (t)->size);
}

/* Write a reference to PLACE to TO.  */
static void
refer (const struct frame *f, uint32_t place, void *to)
{
    uint8_t kind = T (f->m->places.at[place].type)->kind;

    if (kind == t_slice || kind == t_str)
    {
        /* It already is behind such a reference.  */
        memmove (to, address (f, place, 1), 16);

        return;
    }

    const char *at = address (f, place, 0);

    memcpy (to, &at, sizeof at);
}

/* Write the parts of S to TO.  */
static void
fill (const struct frame *f, const stmt_t *s, char *to)
{
    const uint32_t *list = f->m->lists.at + s->list;
    type_t t = baseof (f->m->places.at[s->dst].type);
    const typeinfo_t *x = layout (t);

    memset (to, 0, x->size);

    if (x->kind == t_enum)
    {
        uint32_t tag = itemof (x->numbers, s->op);

        memcpy (to, &tag, T (tagof (t))->bits / 8);
        to += itemof (x->places, s->op);
        x = layout (itemof (x->fields, s->op));
    }

    for (uint32_t i = 0; i < list[0]; i++)
        load_ (f, list[i + 1],
               to
                   + (x->kind == t_ref     ? 8 * i
                      : x->kind == t_array ? i * layout (x->of)->size
                                           : itemof (x->places, i)));
}

/* The values for the names of a quotation.  */
struct inserted
{
    const uint32_t *list;
    const struct frame *f;
};

static node_t
insert (sym_t name, void *data)
{
    const struct inserted *x = data;

    for (uint32_t i = 2; i < x->list[0]; i += 2)
        if (x->list[i] == name)
            return integer (x->f, x->list[i + 1]);

    return 0;
}

/* Run S.  */
static void
run (const struct frame *f, const stmt_t *s)
{
    const mir_t *m = f->m;
    char *to = s->dst ? address (f, s->dst, 0) : NULL;
    type_t t = s->dst ? baseof (m->places.at[s->dst].type) : 0;

    e.pos = s->pos ? s->pos : e.pos;

    if (++e.steps > moststeps)
        fail (e.pos, "this takes too many steps while the program is compiled");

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
                stopped (s);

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
    {
        uint64_t n = word (f, s->a, 1);

        memcpy (to, &n, sizeof n);
        break;
    }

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

        for (uint64_t i = 0; i < T (t)->value; i++)
            load_ (f, s->a, to + i * size);
        break;
    }

    case s_tag:
        memcpy (to, address (f, s->place, 0), layout (t)->size);
        break;

    case s_call:
    {
        const uint32_t *list = m->lists.at + s->list;
        void *args[list[0] + 1];
        size_t used = e.used;

        for (uint32_t i = 0; i < list[0]; i++)
        {
            size_t size = layout (itemof (F (s->fn)->params, i))->size;

            args[i] = e.stack + e.used;
            e.used += (size + 15) & ~(size_t)15;

            if (e.used > mostbytes)
                fail (e.pos, "this takes too much memory while the program is "
                             "compiled");

            load_ (f, list[i + 1], args[i]);
        }

        call (s->fn, args, to);
        e.used = used;
        break;
    }

    case s_offset:
    {
        uint64_t x[2] = { word (f, s->a, 0), 0 }, n = word (f, s->b, 0);

        x[0] += n
                * layout (T (T (t)->of)->kind == t_slice ? T (T (t)->of)->of
                                                         : T (t)->of)
                      ->size;

        if (s->list)
            x[1] = word (f, m->lists.at[s->list + 1], 0) - n;

        memcpy (to, x, layout (t)->size);
        break;
    }

    case s_check:
        if (!integer (f, s->a))
            stopped (s);
        break;

    case s_bound:
        if (word (f, s->a, 0) >= word (f, s->b, 0))
            stopped (s);
        break;

    case s_drop:
        if (!s->a || integer (f, s->a))
        {
            const char *at = address (f, s->place, 0);
            void *args[] = { &at };

            call (s->fn, args, NULL);
        }
        break;

    case s_quote:
    {
        const uint32_t *list = m->lists.at + s->list;
        struct inserted x = { list, f };
        node_t n = copytree (list[1], e.mark, insert, &x);

        memcpy (to, &n, sizeof n);
        break;
    }
    }
}

/* Set all phis of block B, which come from block FROM, at once.  */
static void
arrive (const struct frame *f, const block_t *b, uint32_t from)
{
    char values[b->stmts.n + 1][16];
    uint32_t n = 0;

    for (; n < b->stmts.n && b->stmts.at[n].kind == s_phi; n++)
    {
        const uint32_t *list = f->m->lists.at + b->stmts.at[n].list;

        for (uint32_t i = 1; i < list[0]; i += 2)
            if (list[i] == from)
                load_ (f, list[i + 1], values[n]);
    }

    for (uint32_t i = 0; i < n; i++)
    {
        uint32_t dst = b->stmts.at[i].dst;

        memcpy (address (f, dst, 0), values[i],
                layout (f->m->places.at[dst].type)->size);
    }
}

/* Give each local of M a place in the frame.  */
static void
place_ (mir_t *m)
{
    uint64_t size = 0;

    m->slots = take (m->locals.n * sizeof *m->slots);

    for (uint32_t i = 0; i < m->locals.n; i++)
    {
        const typeinfo_t *t = layout (m->locals.at[i].type);

        size = (size + t->align - 1) / t->align * t->align;
        m->slots[i] = size;
        size += t->size;

        if (size > mostbytes)
            fail (e.pos, "a function has too much memory to run while the "
                         "program is compiled");
    }

    m->frame = (size + 63) & ~63u;
}

/* Run function I.  */
static void
call (inst_t i, void *const *args, void *result)
{
    if (F (i)->isextern)
        fail (e.pos, "`%s` cannot run while the program is compiled",
              F (i)->name);

    ensure (i, st_done);

    mir_t *m = F (i)->mir;

    if (F (i)->state != st_done)
        fail (e.pos, "a constant needs itself");

    if (!m->slots)
        place_ (m);

    size_t used = e.used;
    struct frame f
        = { m, e.stack + ((e.used + 63) & ~(size_t)63), F (i)->glue != 0 };

    e.used = f.at - e.stack + m->frame;

    if (e.used > mostbytes || ++e.calls > mostcalls)
        fail (e.pos, "too many functions call one another while the program is "
                     "compiled");

    memset (f.at, 0, m->frame);

    for (uint32_t k = 0; k < countof (F (i)->params); k++)
        memcpy (local (&f, k + 1), args[k],
                layout (itemof (F (i)->params, k))->size);

    for (uint32_t b = 1, from = 0;;)
    {
        const block_t *x = m->blocks.at + b;

        if (from)
            arrive (&f, x, from);

        for (uint32_t k = 0; k < x->stmts.n; k++)
            if (x->stmts.at[k].kind != s_phi)
                run (&f, x->stmts.at + k);

        if (++e.steps > moststeps)
            fail (e.pos,
                  "this takes too many steps while the program is compiled");

        if (x->end != e_goto && x->end != e_if)
            break;

        from = b;
        b = x->to[x->end == e_if && !integer (&f, x->cond)];
    }

    if (result)
        memcpy (result, f.at + m->slots[0], layout (F (i)->result)->size);

    e.used = used;
    e.calls--;
}

void
evaluate (inst_t i, void *const *args, void *result, uint32_t pos)
{
    if (!e.stack)
    {
        e.stack = pages (1);

        if ((uintptr_t)e.stack % 4096)
            die ("the memory for constants has no page");
    }

    /* An error leaves these behind, so each run has its own.  */
    size_t used = e.used;
    uint32_t steps = e.steps, calls = e.calls, before = e.pos;
    trap_t t;

    e.pos = pos;

    if (!used)
        e.steps = 0;

    if (!trapped (&t))
    {
        untrap (&t);
        e.used = used;
        e.steps = steps;
        e.calls = calls;
        e.pos = before;
        leave ();
    }

    call (i, args, result);
    untrap (&t);
    e.pos = before;

    if (!used)
        e.steps = steps;
}

__typeof__ (expansions) expansions;

node_t
expand (inst_t i, list_t args, uint32_t pos)
{
    void *at[countof (args) + 1];
    node_t trees[countof (args) + 1], result = 0;

    if (F (i)->result != ty_tree)
        fail (pos, "a macro returns an Expr");

    each (a, args)
    {
        if (itemof (F (i)->params, i_a) != ty_tree)
            fail (pos, "the parameters of a macro are Expr");

        trees[i_a] = a;
        at[i_a] = trees + i_a;
    }

    if (expansions.n > 1000000)
        fail (pos, "there are too many calls of macros");

    uint32_t before = e.mark;

    expansions.at[expansions.n]
        = (struct expansion){ F (i)->decl, pos, before };
    e.mark = expansions.n++;
    evaluate (i, at, &result, pos);
    e.mark = before;

    if (!result)
        fail (pos, "this macro returns nothing");

    return result;
}
