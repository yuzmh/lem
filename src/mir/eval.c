/* eval.c - Runs MIR in the compiler, for constants and macros.

   Part of the LEM project, under the MIT License.
   SPDX-License-Identifier: MIT

   Values lie in memory as they do in the program, so a reference is an address.
   This is safe, as only safe code runs here: all its checks are in the MIR, and
   nothing may go through a pointer.  There are no inputs but the arguments, so
   the result always is the same.  */

#include "lem.h"
#include <math.h>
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

/* What `prepare` makes of a function.  */
struct program
{
    uint32_t *slots, frame;
    char *constants;
    struct ready *blocks;
};

/* A function that runs.  */
struct frame
{
    const mir_t *m;
    char *at;
    bool isglue;
};

static void call (inst_t i, void *const *args, void *result);

/* Return the address or `usize` at AT, and write one there.  They have the size
   that they have in the program, so for one of 32 bits, all that a reference
   can lead to is below 4 GB: see `room`.  */
static inline uint64_t
readword (const void *at)
{
    uint64_t n = 0;

    if (target.word == 8)
        memcpy (&n, at, 8);
    else
        memcpy (&n, at, 4);

    return n;
}

static inline void
writeword (void *to, uint64_t n)
{
    if (target.word == 8)
        memcpy (to, &n, 8);
    else if (n >> 32)
        fail (e.pos, "this takes too much memory while the program is "
                     "compiled");
    else
        memcpy (to, &n, 4);
}

#define addressat(at) ((char *)(uintptr_t)readword (at))
#define writeaddress(to, at) writeword (to, (uintptr_t)(at))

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
                fail (e.pos, "nothing goes through a pointer while the program "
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
        const void *at
            = c->kind == c_text
                  ? (const void *)textof (c->a)
                  : blobs.at[c->kind == c_at ? c->a : valueof (c->a)].at;

        writeaddress (to, at);

        if (c->kind == c_text)
            writeword ((char *)to + target.word, lenof (c->a));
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

/* Return word I of O, an address or a length.  */
static uint64_t
word (const struct frame *f, opnd_t o, int i)
{
    char v[16] = { 0 };

    load_ (f, o, v);

    return readword (v + i * target.word);
}

/* Fail as the program would.  */
static void
stopped (const stmt_t *s)
{
    fail (s->pos, "%s while the program is compiled", reasons[s->why]);
}

bool
fold (const stmt_t *s, type_t t, uwide_t a, uwide_t b, uwide_t *to)
{
    a = wrap (t, a);
    b = wrap (t, b);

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
        if (!b)
            return false;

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
    case o_shr:
        if (b >= T (t)->bits)
            return false;

        v = op == o_shl ? a << (unsigned)b
            : issigned  ? (uwide_t)(x >> (unsigned)b)
                        : a >> (unsigned)b;
        break;
    case o_cmp:
        *to = order + 1;

        return true;
    default:
        v = op == o_eq   ? order == 0
            : op == o_ne ? order != 0
            : op == o_lt ? order < 0
            : op == o_le ? order <= 0
            : op == o_gt ? order > 0
                         : order >= 0;
        *to = v;

        return true;
    }

    *to = wrap (t, v);

    return !s->check || (!isover && *to == v);
}

/* Write A op B, two integers of the type T, to TO.  */
static void
compute (const stmt_t *s, type_t t, uwide_t a, uwide_t b, void *to)
{
    uwide_t v;

    if (!fold (s, t, a, b, &v))
        stopped (s);

    memcpy (to, &v,
            (s->op >= o_eq && s->op <= o_ge) || s->op == o_cmp
                ? 1
                : layout (t)->size);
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

        if (op == o_cmp) {
            *(char *)to = x < y ? 0 : x == y ? 1 : 2;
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
                   + (x->kind == t_ref      ? target.word * i
                      : x->kind == t_atomic ? 0
                      : x->kind == t_array  ? i * layout (x->of)->size
                                            : itemof (x->places, i)));

    /* The tag may be in a field of another variant.  */
    if (all)
        writetag (t, s->op, all);
}

/* The values for the names of a quotation.  */
struct inserted
{
    const uint32_t *list;
    const struct frame *f;
};

static node_t
insert (node_t name, void *data)
{
    const struct inserted *x = data;

    for (uint32_t i = 2; i < x->list[0]; i += 2)
        if (x->list[i] == name)
            return integer (x->f, x->list[i + 1]);

    return 0;
}

/* The parts of the tree N that a macro can ask for: its fields or variants, or
   the values of a variant.  */
static list_t
fieldsof (node_t n)
{
    switch (N (n)->kind)
    {
    case n_struct:
    case n_enum:
    case n_fn:
        return N (n)->c;
    case n_variant:
        return N (n)->b;
    case n_items:
    case n_block:
        return partsoftree (n);
    }

    return 0;
}

/* Run S, which asks for a part of a tree, or makes a new one.  */
static void
treeof (const struct frame *f, const stmt_t *s, void *to)
{
    struct
    {
        const char *at;
        uint64_t n;
    } text = { 0 };

    node_t n = 0;
    bool istext = s->op == tr_ident || s->op == tr_text || s->op == tr_error;

    if (istext)
    {
        text.at = (const char *)(uintptr_t)word (f, s->a, 0);
        text.n = word (f, s->a, 1);
    }
    else if (s->op != tr_number)
        n = integer (f, s->a);

    if (istext || s->op == tr_number || s->op == tr_add)
        ;
    else if (!n
             || (N (n)->kind < n_attr && N (n)->kind != n_items
                 && N (n)->kind != n_block))
        fail (e.pos, "this tree is no item, and no part of one");

    const tree_t *x = n ? N (n) : NULL;
    node_t made = 0;

    switch (s->op)
    {
    case tr_error:
        fail (expansions.at[e.mark].pos, "%.*s", (int)text.n, text.at);

    case tr_text:
        made = addnode (n_text, 0, e.pos, intern (text.at, text.n), 0, 0, 0);
        break;

    case tr_ident:
        if (s->b)
        {
            text.at = print ("%.*s%lu", (int)text.n, text.at,
                             (unsigned long)integer (f, s->b));
            text.n = strlen (text.at);
        }

        if (!text.n)
            fail (e.pos, "a name has at least one letter");

        for (uint64_t i = 0; i < text.n; i++)
            if (text.at[i] != '_' && !(text.at[i] >= '0' && text.at[i] <= '9')
                && !((text.at[i] | 32) >= 'a' && (text.at[i] | 32) <= 'z'))
                fail (e.pos, "`%.*s` is not a name", (int)text.n, text.at);

        /* It means what it does where the macro is called.  */
        made = addnode (n_name, 0, e.pos, intern (text.at, text.n), 0, 0,
                        expansions.at[e.mark].mark);
        break;

    case tr_number:
        ints.at[ints.n] = integer (f, s->a);
        made = addnode (n_int, 0, e.pos, ints.n++, 0, 0, 0);
        break;

    case tr_add:
    {
        nums_t all = { 0 };
        node_t both[] = { n, integer (f, s->b) };

        for (int i = 0; i < 2; i++)
            each (y, partsoftree (both[i]))
                push (&all, y);

        made = addnode (n_items, 0, x->pos, listof (all.at, all.n), 0, 0, 0);
        vecdrop (&all);
        break;
    }

    case tr_name:
        if (x->kind < n_attr || x->kind == n_impl || x->kind == n_extern)
            fail (e.pos, "this item has no name");

        writeaddress (to, textof (x->a));
        writeword ((char *)to + target.word, lenof (x->a));
        return;

    case tr_isenum:
        *(bool *)to = x->kind == n_enum;
        return;

    case tr_count:
        writeword (to, countof (fieldsof (n)));
        return;

    case tr_field:
    {
        uint64_t i = integer (f, s->b);
        list_t l = fieldsof (n);

        if (i >= countof (l))
            fail (e.pos, "there is no field %lu", (unsigned long)i);

        made = itemof (l, i);
        break;
    }

    case tr_type:
        if (x->kind == n_member || x->kind == n_param)
            made = x->b;
        else if (x->kind == n_struct || x->kind == n_enum)
        {
            /* The item with the names that it has in <>.  */
            nums_t all = { 0 };

            each (g, x->b)
                push (&all, addnode (n_name, 0, x->pos, N (g)->a, 0, 0, 0));

            made = addnode (n_name, 0, x->pos, x->a, listof (all.at, all.n), 0,
                            expansions.at[e.mark].mark);
            vecdrop (&all);
        }
        else
            fail (e.pos, "this has no type");
        break;
    }

    memcpy (to, &made, sizeof made);
}

/* Run S, an atomic.  Only one thread is here.  */
static void
swap (const struct frame *f, const stmt_t *s, void *to)
{
    type_t t = T (baseof (f->m->places.at[s->place].type))->of;
    size_t size = layout (t)->size;
    char *at = address (f, s->place, 0);
    uwide_t old = 0, a = s->a ? integer (f, s->a) : 0, v = a;
    type_t as = T (t)->kind == t_int ? t : ty_u64;

    /* What a static has is only known when the program runs.  */
    if (at < e.stack || at >= e.stack + mostbytes)
        fail (e.pos, "a static cannot be used while the program is compiled");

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

    e.pos = s->pos ? s->pos : e.pos;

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

        for (uint64_t i = 0; i < T (t)->value; i++)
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
        size_t used = e.used;
        inst_t fn = s->fn;

        if (!fn && s->op)
            fn = itemof (tables.at[word (f, list[1], 1)].all,
                         integer (f, s->a));
        else if (!fn)
            fn = word (f, s->a, 0);

        for (uint32_t i = 0; i < list[0]; i++)
        {
            size_t size = layout (opndtype (m, list[i + 1]))->size;

            args[i] = e.stack + e.used;
            e.used += (size + 15) & ~(size_t)15;

            if (e.used > mostbytes)
                fail (e.pos, "this takes too much memory while the program is "
                             "compiled");

            load_ (f, list[i + 1], args[i]);
        }

        call (fn, args, to);
        e.used = used;
        break;
    }

    case s_atomic:
        if (s->op != at_fence)
            swap (f, s, to);
        break;

    case s_asm:
        fail (e.pos, "assembly does not run while the program is compiled");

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

    case s_tree:
        treeof (f, s, to);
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
    q_slow,
    q_bin,
    q_copy,
    q_bound,
    q_check,
    q_ref
};

/* A statement that is ready to run.  */
struct code
{
    struct where a, b, to;
    uint32_t size;
    uint8_t kind, op, check;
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
            c.kind = q_copy;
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
            c.kind = q_bin;
            c.width = width;
        }
        break;

    case s_bound:
        if (findopnd (m, s->a, isglue, &c.a)
            && findopnd (m, s->b, isglue, &c.b))
            c.kind = q_bound;
        break;

    case s_check:
        if (findopnd (m, s->a, isglue, &c.a))
            c.kind = q_check;
        break;

    case s_ref:
    {
        uint8_t kind = T (m->places.at[s->place].type)->kind;

        if (!isunsized (kind) && findplace (m, s->place, isglue, &c.a)
            && findplace (m, s->dst, isglue, &c.to))
            c.kind = q_ref;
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
    bool isglue = F (i)->glue != 0;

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
            fail (e.pos, "a function has too much memory to run while the "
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
                                      ? q_copy
                                      : q_slow;
            }

        if (b->end == e_if && !findopnd (m, b->cond, isglue, &r->cond))
            fail (e.pos, "this cannot run while the program is compiled");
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
            stopped (s);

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
        stopped (s);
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

    for (uint32_t i = 0; i < r->first; i++)
        if (c[i].kind == q_copy)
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
        fail (e.pos, "`%s` cannot run while the program is compiled",
              F (i)->name);

    if (F (i)->state != st_done)
        ensure (i, st_done);

    mir_t *m = F (i)->mir;

    if (F (i)->state != st_done)
        fail (e.pos, "a constant needs itself");

    if (!m->program)
        prepare (i);

    const struct program *p = m->program;
    size_t used = e.used;
    struct frame f
        = { m, e.stack + ((e.used + 63) & ~(size_t)63), F (i)->glue != 0 };
    char *const base[2] = { f.at, p->constants };

    e.used = f.at - e.stack + p->frame;

    if (e.used > mostbytes || ++e.calls > mostcalls)
        fail (e.pos, "too many functions call one another while the program is "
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

        e.steps += r->n + 1;

        if (e.steps > moststeps)
            fail (x->stmts.n && x->stmts.at[0].pos ? x->stmts.at[0].pos : e.pos,
                  "this takes too many steps while the program is compiled");

        for (uint32_t k = r->first; k < r->n; k++)
        {
            const struct code *c = r->codes + k;

            switch (c->kind)
            {
            case q_slow:
                run (&f, x->stmts.at + k);
                break;

            case q_bin:
                runbin (c, x->stmts.at + k, base);
                break;

            case q_copy:
                move (find (base, &c->to), find (base, &c->a), c->size);
                break;

            case q_bound:
                if (readword (find (base, &c->a))
                    >= readword (find (base, &c->b)))
                    stopped (x->stmts.at + k);
                break;

            case q_check:
                if (!*find (base, &c->a))
                    stopped (x->stmts.at + k);
                break;

            case q_ref:
                writeaddress (find (base, &c->to), find (base, &c->a));
                break;
            }
        }

        if (x->end != e_goto && x->end != e_if)
            break;

        from = b;
        b = x->to[x->end == e_if && !*find (base, &r->cond)];
    }

    if (result)
        memcpy (result, f.at + p->slots[0], T (F (i)->result)->size);

    e.used = used;
    e.calls--;
}

void
evaluate (inst_t i, void *const *args, void *result, uint32_t pos)
{
    /* The last function may begin just before the end of what is allowed.  */
    if (!e.stack)
        e.stack = room (2 * mostbytes + 4096);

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
expand (inst_t i, list_t args, uint32_t pos, uint32_t mark, bool isitem)
{
    const instinfo_t *f = F (i);
    const tree_t *x = N (D (f->decl)->node);
    uint32_t n = countof (x->c), count = countof (args);
    void *at[n + 1];
    node_t *trees = take ((count + 1) * sizeof *trees), result = 0;
    char rest[16];

    if (f->result != ty_tree)
        fail (x->pos, "a macro returns an Expr or Items");

    each (a, args)
        trees[i_a] = a;

    each (p, x->c)
    {
        type_t t = itemof (f->params, i_p);

        /* The last one can take all that are left.  */
        if (t != ty_tree && T (t)->kind == t_ref)
        {
            writeaddress (rest, trees + i_p);
            writeword (rest + target.word, count - i_p);
            at[i_p] = rest;
        }
        else if (t != ty_tree)
            fail (N (p)->pos, "a macro has parameters of the types Expr, Type "
                              "and Item, and [Expr] at the end");
        else
            at[i_p] = trees + i_p;
    }

    if (expansions.n > 1000000)
        fail (pos, "there are too many calls of macros");

    uint32_t before = e.mark;

    expansions.at[expansions.n]
        = (struct expansion){ f->decl, pos, mark, before, 0, isitem };
    e.mark = expansions.n++;

    trap_t t;

    if (!trapped (&t))
    {
        untrap (&t);
        e.mark = before;
        leave ();
    }

    evaluate (i, at, &result, pos);
    untrap (&t);
    e.mark = before;

    if (!result)
        fail (pos, "this macro returns nothing");

    return result;
}
