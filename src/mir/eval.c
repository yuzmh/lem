/* eval.c - Runs MIR in the compiler, for constants and macros.

   Part of the Melo project, under the MIT License.
   SPDX-License-Identifier: MIT

   Values lie in memory as they do in the program, so a reference is an address.
   This is safe, as only safe code runs here: all its checks are in the MIR, and
   nothing may go through a pointer.  There are no inputs but the arguments, so
   the result always is the same.  */

#include "mir/code.h"

/* What one run may take.  */
#define moststeps 50000000u

struct running running;

/* Return where the local L is.  */
static char *
local (const struct frame *f, uint32_t l)
{
    return (char *)f + f->m->program->slots[l];
}

/* Return the address of PLACE.  */
static char *
address (const struct frame *f, uint32_t place)
{
    const place_t *p = f->m->places.at + place;
    type_t t = f->m->locals.at[p->local].type;
    char *at = local (f, p->local);

    for (uint32_t i = 0; i < p->n; i++)
    {
        proj_t x = f->m->projs.at[p->first + i];
        const typeinfo_t *y = layout (baseof (t));

        if (x.kind != p_deref && x.kind != p_index)
        {
            at += itemof (y->places, x.a);
            t = itemof (y->fields, x.a);
            continue;
        }

        t = y->of;
        at = x.kind == p_deref
                 ? addressat (at)
                 : at + readword (local (f, x.a)) * layout (t)->size;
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

        memmove (to, address (f, place),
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

/* Run S, an atomic.  Only one thread is here.  */
static void
swap (const struct frame *f, const stmt_t *s, void *to)
{
    type_t t = baseof (f->m->places.at[s->place].type);
    size_t size = layout (t)->size;
    char *at = address (f, s->place);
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

    /* The others are operators.  */
    static const op_t ops[]
        = { [at_add] = o_addw, [at_sub] = o_subw, [at_and] = o_and,
            [at_or] = o_or,    [at_xor] = o_xor,  [at_min] = o_lt,
            [at_max] = o_gt };

    if (s->op == at_load)
        return;

    if (s->op == at_cas)
        v = old == a ? integer (f, s->b) : old;
    else if (s->op >= at_add)
        fold (&(stmt_t){ .op = ops[s->op] }, as, old, a, &v);

    if (s->op == at_min || s->op == at_max)
        v = v ? old : a;

    memcpy (at, &v, size);
}

/* Run S, which code.c has no codes for.  */
static void
runslow (const struct frame *f, const stmt_t *s)
{
    const mir_t *m = f->m;
    char *to = s->dst ? address (f, s->dst) : NULL;
    type_t t = s->dst ? baseof (m->places.at[s->dst].type) : 0;

    running.pos = s->pos && !m->program->isother ? s->pos : running.pos;

    switch (s->kind)
    {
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
        {
            uwide_t v;

            if (!fold (s, of, integer (f, s->a), integer (f, s->b), &v))
                stopped (m, s);

            memcpy (to, &v, layout (t)->size);
        }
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

    case s_len:
        fail (running.pos,
              "what is in an object is only known when the program runs");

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
                                address (f, s->place));

        memcpy (to, &tag, layout (t)->size);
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

    case s_tree:
        treeof (f, s, to);
        break;

    case s_quote:
        quoteof (f, s, to);
        break;
    }
}

/* The word N of the frame that runs.  */
static inline uint64_t
getword (const struct frame *f, uint32_t n)
{
    uint64_t v;

    memcpy (&v, (const char *)f + n, sizeof v);

    return v;
}

static inline void
setword (struct frame *f, uint32_t n, uint64_t v)
{
    memcpy ((char *)f + n, &v, sizeof v);
}

/* Begin a frame of function I at F, where its arguments are.  */
static void
enter (struct frame *f, inst_t i)
{
    const struct program *p = F (i)->mir->program;

    running.used = (char *)f - running.stack + p->frame;

    if (running.used > mostbytes)
        fail (running.pos, "too many functions call one another while the "
                           "program is compiled");

    f->self = (uintptr_t)f;
    f->m = F (i)->mir;
    memset ((char *)f + p->cleared, 0, p->poolat - p->cleared);
    memcpy ((char *)f + p->poolat, p->pool, p->npool * sizeof *p->pool);
}

/* Make function I ready, which can run others.  */
static void
ready (inst_t i)
{
    if (F (i)->isextern)
        fail (running.pos, "`%s` cannot run while the program is compiled",
              F (i)->name);

    if (F (i)->state != st_done)
        ensure (i, st_done);

    if (F (i)->state != st_done)
        fail (running.pos, "a constant needs itself");

    if (!F (i)->mir->program)
        prepare (i);
}

/* Run the function whose frame is F, and write its result to RESULT.  */
static void
go (struct frame *f, void *result)
{
#define one(name) &&on_##name,
#define more(name) widths (each_, name)
#define real(name) reals (each_, name)
#define each_(name, width, t) &&on_##name##width,
    static const void *const all[] = { eachcode (one, more, real) };
#undef one
#undef more
#undef real
#undef each_

    const struct program *p = f->m->program;
    const struct code *c = p->codes;

    /* Each code jumps to the next one itself, so that the processor learns
       what follows each.  */
#define run() goto *all[c->op]
#define next()                                                                 \
    do                                                                         \
    {                                                                          \
        c++;                                                                   \
        run ();                                                                \
    } while (0)
#define A getword (f, c->a)
#define B getword (f, c->b)
#define TO getword (f, c->to)
#define set(v) setword (f, c->to, (uint64_t)(v))
#define behind(x) ((char *)(uintptr_t)(x))
#define statement p->from[c - p->codes]
#define need(x)                                                                \
    if (__builtin_expect (!(x), 0))                                            \
    stopped (f->m, statement)
#define count()                                                                \
    if ((running.steps += c->n) > moststeps)                                   \
    fail (running.pos, "this takes too many steps while the program is "       \
                       "compiled")

/* A code that only sets a word, */
#define gives(name, v)                                                         \
    on_##name : set (v);                                                       \
    next ();

/* and one for each width.  */
#define loads(name, width, t)                                                  \
    on_##name##width:                                                          \
    {                                                                          \
        t v;                                                                   \
                                                                               \
        memcpy (&v, behind (A) + c->n, sizeof v);                              \
        set (v);                                                               \
        next ();                                                               \
    }
#define stores(name, width, t)                                                 \
    on_##name##width:                                                          \
    {                                                                          \
        t v = (t)A;                                                            \
                                                                               \
        memcpy (behind (TO) + c->n, &v, sizeof v);                             \
        next ();                                                               \
    }
#define wraps(name, width, t) gives (name##width, (t)A)
#define fits(name, width, t)                                                   \
    on_##name##width:                                                          \
    {                                                                          \
        t v;                                                                   \
                                                                               \
        need (!__builtin_##name##_overflow ((t)A, (t)B, &v) || !c->n);         \
        set (v);                                                               \
        next ();                                                               \
    }
#define divides(name, width, t, sign)                                          \
    on_##name##width:                                                          \
    {                                                                          \
        t a = (t)A, b = (t)B, v = 0;                                           \
                                                                               \
        /* The lowest number has no opposite.  */                              \
        need (b                                                                \
              && !(width > 3 && b == (t) - 1                                   \
                   && __builtin_sub_overflow (v, a, &v)));                     \
        set ((t)(a sign b));                                                   \
        next ();                                                               \
    }
#define divs(name, width, t) divides (name, width, t, /)
#define rems(name, width, t) divides (name, width, t, %)
#define shifts(name, width, t)                                                 \
    on_##name##width : need (B < 8 * sizeof (t));                              \
    set ((t)(A << B));                                                         \
    next ();
#define floats(name, width, t, ...)                                            \
    on_##name##width:                                                          \
    {                                                                          \
        t a, b, v;                                                             \
        uint64_t x = A, y = B;                                                 \
                                                                               \
        memcpy (&a, &x, sizeof a);                                             \
        memcpy (&b, &y, sizeof b);                                             \
        x = 0;                                                                 \
        __VA_ARGS__;                                                           \
        set (x);                                                               \
        next ();                                                               \
    }
#define computes(name, width, t, sign)                                         \
    floats (name, width, t, v = a sign b; memcpy (&x, &v, sizeof v))
#define compares(name, width, t, sign)                                         \
    floats (name, width, t, (void)v; x = a sign b)
#define fadds(name, width, t) computes (name, width, t, +)
#define fsubs(name, width, t) computes (name, width, t, -)
#define fmuls(name, width, t) computes (name, width, t, *)
#define fdivs(name, width, t) computes (name, width, t, /)
#define feqs(name, width, t) compares (name, width, t, ==)
#define fnes(name, width, t) compares (name, width, t, !=)
#define flts(name, width, t) compares (name, width, t, <)
#define fles(name, width, t) compares (name, width, t, <=)

    run ();

    gives (copy, A);
    gives (lea, A + c->n);
    gives (step, A + B * c->n);
    gives (and, A & B);
    gives (or, A | B);
    gives (xor, A ^ B);
    gives (eq, A == B);
    gives (ne, A != B);
    gives (ltu, A < B);
    gives (leu, A <= B);
    gives (lts, (int64_t)A < (int64_t)B);
    gives (les, (int64_t)A <= (int64_t)B);
    gives (cmpu, (A > B) - (A < B) + 1);
    gives (cmps, ((int64_t)A > (int64_t)B) - ((int64_t)A < (int64_t)B) + 1);

    widths (loads, load);
    widths (stores, store);
    widths (wraps, wrap);
    widths (fits, add);
    widths (fits, sub);
    widths (fits, mul);
    widths (divs, div);
    widths (rems, rem);
    widths (shifts, shl);
    reals (fadds, fadd);
    reals (fsubs, fsub);
    reals (fmuls, fmul);
    reals (fdivs, fdiv);
    reals (feqs, feq);
    reals (fnes, fne);
    reals (flts, flt);
    reals (fles, fle);

on_shru:
    need (B < c->n);
    set (A >> B);
    next ();

on_shrs:
    need (B < c->n);
    set ((int64_t)A >> B);
    next ();

on_far:
    set (readword ((char *)f + c->a));
    next ();

on_near:
    {
        uint64_t v = A;

        set (0);
        writeword ((char *)f + c->to, v);
        next ();
    }

on_move:
    memmove (behind (TO), behind (A), c->n);
    next ();

on_zero:
    memset (behind (TO), 0, c->n);
    next ();

on_check:
    need (A);
    next ();

on_bound:
    need (A < B);
    next ();

on_skip:
    c += A ? 0 : c->n;
    next ();

on_go:
    count ();
    c = p->codes + c->to;
    run ();

on_either:
    count ();
    c = p->codes + (A ? c->to : c->b);
    run ();

on_callby:
on_call:
    {
        const stmt_t *s = statement;
        struct frame *to = (struct frame *)((char *)f + p->frame);
        inst_t i = c->n;

        if (!p->isother && s->pos)
            running.pos = s->pos;

        if (!i)
            i = s->op ? itemof (
                            tables.at[word (f, f->m->lists.at[s->list + 1], 1)]
                                .all,
                            integer (f, s->a))
                      : word (f, s->a, 0);

        if (F (i)->state != st_done || !F (i)->mir || !F (i)->mir->program)
        {
            running.used = (char *)to - running.stack + ((c->b + 63) & ~63u);
            ready (i);
        }

        enter (to, i);
        to->from = f;
        to->back = c;
        f = to;
        p = f->m->program;
        c = p->codes;
        run ();
    }

on_result:
on_results:
    {
        const struct code *back = f->back;
        uint64_t v = A;

        count ();

        if (!f->from)
        {
            if (c->op == j_results)
                memcpy (result, behind (v), c->b);
            else
                memcpy (result, &v, layout (f->m->locals.at[0].type)->size);

            return;
        }

        running.used = (char *)f - running.stack;

        uint32_t size = c->b;
        bool isword = c->op == j_result;

        f = f->from;
        p = f->m->program;
        c = back;

        if (isword)
            set (v);
        else if (size && TO)
            memcpy (behind (TO), behind (v), size);

        next ();
    }

on_value:
    running.pos = statement && statement->pos && !p->isother ? statement->pos
                                                             : running.pos;
    load_ (f, opnd (v_const, c->n), (char *)f + c->to);
    next ();

on_pointer:
    fail (running.pos,
          "nothing goes through a pointer while the program is compiled");

on_slow:
    runslow (f, statement);
    next ();
}

void
evaluate (inst_t i, void *const *args, void *result, uint32_t pos)
{
    /* The last function may begin just before the end of what is allowed.  */
    if (!running.stack)
        running.stack = room (2 * mostbytes + 4096);

    /* An error leaves these behind, so each run has its own.  */
    size_t used = running.used;
    uint32_t steps = running.steps, before = running.pos;
    trap_t t;

    running.pos = pos;

    if (!used)
        running.steps = 0;

    if (!trapped (&t))
    {
        untrap (&t);
        running.used = used;
        running.steps = steps;
        running.pos = before;
        leave ();
    }

    ready (i);

    struct frame *f
        = (struct frame *)(running.stack + ((running.used + 63) & ~(size_t)63));

    enter (f, i);
    f->from = NULL;

    each (t_, F (i)->params)
    {
        setword (f, f->m->program->slots[i_t_ + 1], 0);
        memcpy (local (f, i_t_ + 1), args[i_t_], T (t_)->size);
    }

    go (f, result);
    running.used = used;
    untrap (&t);
    running.pos = before;

    if (!used)
        running.steps = steps;
}
