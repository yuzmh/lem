/* code.c - Makes the codes that eval.c runs.

   Part of the Melo project, under the MIT License.
   SPDX-License-Identifier: MIT  */

#include "mir/code.h"

/* What is made now.  */
static struct coder
{
    mir_t *m;
    struct program *p;
    vec (struct code) codes;
    vec (const stmt_t *) from;
    vec (uint64_t) pool;
    const stmt_t *s;  /* The statement,  */
    nums_t temps;     /* the words for what it needs meanwhile, */
    uint32_t used;    /* and how many of them it has.  */
    uint32_t *consts; /* Where each constant is, or 0.  */
    bool *isword;     /* Which locals are words.  */
    nums_t labels;    /* The code of each block, and of ways between them.  */
    uint32_t since;   /* The first code whose steps are not counted.  */
    bool isglue;
} k;

/* An address: N bytes behind the one in the word AT.  */
struct spot
{
    uint32_t at, n;
};

int
widthof (type_t t)
{
    const typeinfo_t *x = T (baseof (t));
    uint64_t size = layout (t)->size;

    if (t == ty_f32 || t == ty_f64)
        return t == ty_f32 ? 2 : 3;

    if ((x->kind != t_int && x->kind != t_bool && x->kind != t_ref
         && x->kind != t_ptr && x->kind != t_fn)
        || !size || size > 8)
        return -1;

    return __builtin_ctzll (size) | (x->issigned && x->kind == t_int) << 2;
}

uint32_t
nextslot (uint32_t *n, type_t t)
{
    const typeinfo_t *x = layout (t);
    uint64_t align = x->align > 8 ? x->align : 8;
    uint64_t at = (*n + align - 1) / align * align;
    uint64_t end = at + ((x->size + 7) & ~UINT64_C (7));

    if (end > mostbytes)
        fail (running.pos, "a function has too much memory to run while the "
                           "program is compiled");

    *n = end;

    return at;
}

/* Add a code.  */
static struct code *
emit (int op, uint32_t to, uint32_t a, uint32_t b, uint32_t n)
{
    push (&k.codes, (struct code){ a, b, to, n, op, false });
    push (&k.from, k.s);

    return &k.codes.at[k.codes.n - 1];
}

/* Return a word that begins with V.  */
static uint32_t
pooled (uint64_t v)
{
    push (&k.pool, v);

    return k.p->poolat + 8 * (k.pool.n - 1);
}

/* Return a word that this statement can use.  */
static uint32_t
temp (void)
{
    if (k.used == k.temps.n)
        push (&k.temps, pooled (0));

    return k.temps.at[k.used++];
}

/* Return a word with the address S, which is OUT of this frame or not.  */
static uint32_t
wordof (struct spot s, bool isout)
{
    if (!s.n && !isout)
        return s.at;

    uint32_t to = temp ();

    emit (j_lea, to, s.at, 0, s.n)->isout = isout;

    return to;
}

/* Return the value of the local L if it is a word, or else put it in one.  */
static uint32_t
localword (uint32_t l)
{
    if (k.isword[l])
        return k.p->slots[l];

    uint32_t to = temp ();

    emit (j_load + widthof (k.m->locals.at[l].type), to, 0, 0, k.p->slots[l]);

    return to;
}

/* Return where PLACE is, without its last LESS steps.  */
static struct spot
spotof (uint32_t place, uint32_t less)
{
    const mir_t *m = k.m;
    const place_t *p = m->places.at + place;
    type_t t = m->locals.at[p->local].type;
    struct spot s = { 0, k.p->slots[p->local] };

    for (uint32_t i = 0; i + less < p->n; i++)
    {
        proj_t x = m->projs.at[p->first + i];
        const typeinfo_t *y = layout (baseof (t));

        if (x.kind == p_deref)
        {
            if (y->kind == t_ptr && !k.isglue)
                emit (j_pointer, 0, 0, 0, 0);

            /* A word of this frame needs no step.  */
            if (target.word == 8 && !s.at)
                s.at = s.n;
            else
            {
                uint32_t to = temp ();

                emit (j_load + __builtin_ctz (target.word), to, s.at, 0, s.n);

                if (target.word < 8)
                    emit (j_far, to, to, 0, 0);

                s.at = to;
            }

            s.n = 0;
            t = y->of;
        }
        else if (x.kind == p_index)
        {
            uint32_t by = localword (x.a), to = temp ();

            t = y->of;
            emit (j_step, to, s.at, by, layout (t)->size);
            s.at = to;
        }
        else
        {
            s.n += itemof (y->places, x.a);
            t = itemof (y->fields, x.a);
        }
    }

    return s;
}

/* Return where the constant O is.  */
static struct spot
constspot (opnd_t o)
{
    const constant_t *c = k.m->constants.at + indexof (o);
    uint32_t *at = k.consts + indexof (o);

    if (c->kind == c_blob)
        return (struct spot){
            *at ? *at : (*at = pooled ((uintptr_t)blobs.at[c->a].at)), 0
        };

    if (c->kind == c_bits || c->kind == c_fn || c->kind == c_table)
    {
        if (!*at)
        {
            type_t t = baseof (c->type);
            uwide_t v = T (t)->kind == t_int ? wrap (t, c->bits) : c->bits;

            *at = pooled (v);
            pooled (v >> 64);
        }

        return (struct spot){ 0, *at };
    }

    /* What a static has is only asked for when this runs.  */
    if (!*at)
    {
        *at = pooled (0);
        pooled (0);
    }

    emit (j_value, *at, 0, 0, indexof (o));

    return (struct spot){ 0, *at };
}

/* Return where O is.  */
static struct spot
opndspot (opnd_t o)
{
    return kindof (o) == v_const ? constspot (o) : spotof (indexof (o), 0);
}

/* Return a word with O, whose type has the width W.  A new one is WANT, if this
   is not 0.  */
static uint32_t
word_ (opnd_t o, int w, uint32_t want)
{
    if (kindof (o) == v_const)
        return constspot (o).n;

    const place_t *p = k.m->places.at + indexof (o);

    if (!p->n && k.isword[p->local])
        return k.p->slots[p->local];

    struct spot s = spotof (indexof (o), 0);
    uint32_t to = want ? want : temp ();

    emit (j_load + w, to, s.at, 0, s.n);

    return to;
}

/* Return O, a number, a reference or a bool, as a word.  */
static uint32_t
operand (opnd_t o)
{
    return word_ (o, widthof (opndtype (k.m, o)), 0);
}

/* Copy SIZE bytes from FROM to TO, which is OUT of this frame or not.  */
static void
copy (struct spot to, struct spot from, uint64_t size, bool isout)
{
    if (!to.at && !from.at && !(size & 7) && size <= 32)
    {
        for (uint32_t i = 0; i < size; i += 8)
            emit (j_copy, to.n + i, from.n + i, 0, 0)->isout = isout;

        return;
    }

    uint32_t a = wordof (from, false), b = wordof (to, isout);

    emit (j_move, b, a, 0, size);
}

/* Write O to TO.  */
static void
write (struct spot to, opnd_t o)
{
    type_t t = opndtype (k.m, o);
    int w = widthof (t);

    if (w < 0)
        copy (to, opndspot (o), layout (t)->size, false);
    else
    {
        uint32_t v = word_ (o, w, 0);

        emit (j_store + (w & 3), to.at, v, 0, to.n);
    }
}

/* Return the word that is PLACE, or 0 if this is no word.  */
static uint32_t
placeword (uint32_t place)
{
    const place_t *p = k.m->places.at + place;

    return !p->n && k.isword[p->local] ? k.p->slots[p->local] : 0;
}

/* Return the word for what a statement sets, and write it to the place of the
   statement, if this is no word.  */
static uint32_t
begin (void)
{
    uint32_t at = placeword (k.s->dst);

    return at ? at : temp ();
}

static void
end (uint32_t v)
{
    if (placeword (k.s->dst))
        return;

    struct spot s = spotof (k.s->dst, 0);
    uint64_t size = layout (k.m->places.at[k.s->dst].type)->size;

    emit (j_store + __builtin_ctzll (size), s.at, v, 0, s.n);
}

/* What `run` does, which writes what it makes as a program does.  */
static void
slow (void)
{
    emit (j_slow, 0, 0, 0, 0);

    uint32_t at = k.s->dst ? placeword (k.s->dst) : 0;

    if (at)
        emit (j_wrap + widthof (k.m->places.at[k.s->dst].type), at, at, 0, 0);
}

static void
nothing (void)
{
}

static void
use (void)
{
    uint32_t at = placeword (k.s->dst);

    if (!at)
    {
        write (spotof (k.s->dst, 0), k.s->a);

        return;
    }

    uint32_t v = word_ (k.s->a, widthof (k.m->places.at[k.s->dst].type), at);

    if (v != at)
        emit (j_copy, at, v, 0, 0);
}

static void
binary (void)
{
    /* The one for numbers without a sign, and for each float.  Those of the
       first kind have one for each width if ISWIDE.  */
    static const struct
    {
        uint8_t op, real;
        bool iswide, hassign, isturned;
    } all[] = {
        [o_add] = { j_add, j_fadd, .iswide = true },
        [o_sub] = { j_sub, j_fsub, .iswide = true },
        [o_mul] = { j_mul, j_fmul, .iswide = true },
        [o_addw] = { j_add, 0, .iswide = true },
        [o_subw] = { j_sub, 0, .iswide = true },
        [o_mulw] = { j_mul, 0, .iswide = true },
        [o_div] = { j_div, j_fdiv, .iswide = true },
        [o_rem] = { j_rem, 0, .iswide = true },
        [o_shl] = { j_shl, 0, .iswide = true },
        [o_shr] = { j_shru, 0, .hassign = true },
        [o_and] = { j_and },
        [o_or] = { j_or },
        [o_xor] = { j_xor },
        [o_eq] = { j_eq, j_feq },
        [o_ne] = { j_ne, j_fne },
        [o_lt] = { j_ltu, j_flt, .hassign = true },
        [o_le] = { j_leu, j_fle, .hassign = true },
        [o_gt] = { j_ltu, j_flt, .hassign = true, .isturned = true },
        [o_ge] = { j_leu, j_fle, .hassign = true, .isturned = true },
        [o_cmp] = { j_cmpu, 0, .hassign = true },
    };

    const stmt_t *s = k.s;
    type_t t = opndtype (k.m, s->a);
    int w = widthof (t);
    bool isreal = T (baseof (t))->kind == t_float;
    int op = isreal ? all[s->op].real : all[s->op].op;

    if (w < 0 || (isreal && !op))
    {
        slow ();

        return;
    }

    uint32_t a = operand (s->a), b = operand (s->b), to = begin ();
    uint32_t n = op == j_shru ? 8u << (w & 3) : s->check == x_checked;

    op += isreal               ? w - 2
          : all[s->op].iswide  ? w
          : all[s->op].hassign ? w >> 2
                               : 0;

    if (all[s->op].isturned)
        emit (op, to, b, a, n);
    else
        emit (op, to, a, b, n);

    end (to);
}

static void
unary (void)
{
    const stmt_t *s = k.s;
    type_t t = opndtype (k.m, s->a);
    int w = widthof (t);
    uint8_t kind = T (baseof (t))->kind;

    if (w < 0)
    {
        slow ();

        return;
    }

    uint32_t a = operand (s->a), to = begin ();

    if (kind == t_float)
        emit (j_xor, to, a, pooled (UINT64_C (1) << (w == 2 ? 31 : 63)), 0);
    else if (s->op == o_neg)
        emit (j_sub + w, to, pooled (0), a, s->check == x_checked);
    else
        emit (j_xor, to, a,
              pooled (kind == t_bool
                          ? 1
                          : ~UINT64_C (0) >> (w < 3 ? 64 - (8 << w) : 0)),
              0);

    end (to);
}

static void
cast (void)
{
    const stmt_t *s = k.s;
    type_t to = k.m->places.at[s->dst].type, from = opndtype (k.m, s->a);
    int w = widthof (to), v = widthof (from);
    uint8_t kind = T (baseof (to))->kind, old = T (baseof (from))->kind;
    bool isnumber = kind <= t_int && old <= t_int;

    if (w >= 0 && v >= 0
        && (isnumber || (s->op && (w & 3) == (v & 3))
            || (target.word == 8 && kind != t_float && old != t_float)))
    {
        uint32_t a = operand (s->a), at = begin ();

        emit (j_wrap + w, at, a, 0, 0);
        end (at);
    }
    else
        slow ();
}

static void
refer (void)
{
    const stmt_t *s = k.s;

    /* It already is behind such a reference.  */
    if (isunsized (T (k.m->places.at[s->place].type)->kind))
    {
        struct spot from = spotof (s->place, 1);

        copy (spotof (s->dst, 0), from, 2 * target.word, false);

        return;
    }

    struct spot from = spotof (s->place, 0);
    uint32_t to = begin ();

    emit (j_lea, to, from.at, 0, from.n);

    if (target.word < 8)
        emit (j_near, to, to, 0, 0);

    end (to);
}

static void
length (void)
{
    struct spot from = opndspot (k.s->a);
    uint32_t to = begin ();

    /* This fails for an object.  */
    if (T (T (baseof (opndtype (k.m, k.s->a)))->of)->kind == t_dyn)
        slow ();

    emit (j_load + __builtin_ctz (target.word), to, from.at, 0,
          from.n + target.word);
    end (to);
}

static void
make (void)
{
    const stmt_t *s = k.s;
    const mir_t *m = k.m;
    const uint32_t *list = m->lists.at + s->list;
    type_t t = baseof (m->places.at[s->dst].type);
    const typeinfo_t *x = layout (t);
    struct spot to = spotof (s->dst, 0), all = to;
    uint64_t size = x->size, filled = 0;
    bool isenum = x->kind == t_enum, isapart = m->places.at[s->dst].n;
    uint32_t l = m->places.at[s->dst].local;

    /* The parts may come from what gets the result.  */
    for (uint32_t i = 1; i <= list[0]; i++)
        isapart |= hasplace (list[i])
                   && (m->places.at[indexof (list[i])].local == l
                       || (m->locals.at[l].isborrowed
                           && isoutside (m, indexof (list[i]), 0)));

    if (isapart && size)
    {
        to = (struct spot){ 0, pooled (0) };

        for (uint64_t i = 8; i < size; i += 8)
            pooled (0);
    }

    struct spot first = to;

    for (uint32_t i = 1; i <= list[0]; i++)
        filled += layout (opndtype (m, list[i]))->size;

    /* What is between the parts is the same each time.  */
    if (filled < size)
        emit (j_zero, wordof (to, false), 0, 0, size);

    if (isenum)
    {
        to.n += itemof (x->places, s->op);
        x = layout (itemof (x->fields, s->op));
    }

    for (uint32_t i = 0; i < list[0]; i++)
    {
        uint32_t used = k.used;
        uint64_t at = isfat (t)            ? target.word * i
                      : x->kind == t_array ? i * layout (x->of)->size
                                           : itemof (x->places, i);

        write ((struct spot){ to.at, to.n + at }, list[i + 1]);
        k.used = used;
    }

    /* The tag may be in a field of another variant.  */
    uint64_t tag;

    if (isenum && size && tagfor (t, s->op, &tag) && tagsize (t))
        emit (j_store + __builtin_ctz (tagsize (t)), first.at, pooled (tag), 0,
              first.n + T (t)->tagat);

    if (isapart)
        copy (all, first, size, false);
}

/* Call FN, or if it is 0 what K.S says, with what was written for it.  */
static void
callwith (inst_t fn, uint32_t size)
{
    uint32_t dst = k.s->kind == s_call ? k.s->dst : 0;
    int w = dst ? widthof (k.m->places.at[dst].type) : 0;
    uint32_t to = !dst ? temp () : w >= 0 ? begin () : 0;

    /* A function may return what nobody wants.  */
    if (!dst)
        emit (j_copy, to, pooled (0), 0, 0);
    else if (w < 0)
    {
        struct spot s = spotof (dst, 0);

        emit (j_lea, to = temp (), s.at, 0, s.n);
    }

    emit (fn ? j_call : j_callby, to, 0, size, fn);

    if (dst && w >= 0)
        end (to);
}

static void
call (void)
{
    const uint32_t *list = k.m->lists.at + k.s->list;
    uint32_t n = list[0], size = sizeof (struct frame);
    struct spot from[n + 1];

    /* A constant can need a function that runs where the arguments will be.  */
    for (uint32_t i = 0; i < n; i++)
    {
        int w = widthof (opndtype (k.m, list[i + 1]));

        from[i] = w < 0 ? opndspot (list[i + 1])
                        : (struct spot){ 0, word_ (list[i + 1], w, 0) };
    }

    for (uint32_t i = 0; i < n; i++)
    {
        type_t t = opndtype (k.m, list[i + 1]);
        struct spot to = { 0, nextslot (&size, t) };

        copy (to, from[i], widthof (t) < 0 ? layout (t)->size : 8, true);
    }

    callwith (k.s->fn, size);
}

static void
drop (void)
{
    const stmt_t *s = k.s;
    uint32_t size = sizeof (struct frame);

    if (s->a)
        emit (j_skip, 0, operand (s->a), 0, 0);

    uint32_t skip = k.codes.n - 1;
    struct spot at = spotof (s->place, 0);
    uint32_t v = temp ();

    emit (j_lea, v, at.at, 0, at.n);

    if (target.word < 8)
        emit (j_near, v, v, 0, 0);

    emit (j_copy, nextslot (&size, ty_usize), v, 0, 0)->isout = true;
    callwith (s->fn, size);

    if (s->a)
        k.codes.at[skip].n = k.codes.n - 1 - skip;
}

static void
check (void)
{
    uint32_t a = operand (k.s->a);

    if (k.s->kind == s_bound)
        emit (j_bound, 0, a, operand (k.s->b), 0);
    else
        emit (j_check, 0, a, 0, 0);
}

static void (*const makers[]) (void) = {
    [s_none] = nothing,   [s_use] = use,      [s_bin] = binary,
    [s_un] = unary,       [s_cast] = cast,    [s_ref] = refer,
    [s_addr] = refer,     [s_len] = length,   [s_make] = make,
    [s_fill] = slow,      [s_tag] = slow,     [s_call] = call,
    [s_offset] = slow,    [s_check] = check,  [s_bound] = check,
    [s_assume] = nothing, [s_drop] = drop,    [s_dead] = nothing,
    [s_tree] = slow,      [s_quote] = slow,   [s_atomic] = slow,
    [s_asm] = slow,       [s_compare] = slow, [s_copy] = slow,
    [s_math] = slow,      [s_does] = slow,    [s_lanes] = slow,
    [s_phi] = nothing,
};

/* Return the steps that nobody has counted yet.  */
static uint32_t
steps (void)
{
    uint32_t n = k.codes.n - k.since + 1;

    k.since = k.codes.n + 1;

    return n;
}

/* Set the phis of block B, where it comes from block FROM, all at once.  */
static void
arrive (uint32_t from, uint32_t b)
{
    vec (struct spot) all = { 0 }; /* Words, and what each gets.  */
    bool istangled = false;

    k.used = 0;

    eachstmt (s, k.m->blocks.at + b)
    {
        if (s->kind != s_phi)
            break;

        const uint32_t *list = k.m->lists.at + s->list;
        type_t t = k.m->places.at[s->dst].type;
        uint32_t to = spotof (s->dst, 0).n, x = 1;
        int w = widthof (t);

        while (list[x] != from)
            x += 2;

        uint32_t v
            = w < 0 ? opndspot (list[x + 1]).n : word_ (list[x + 1], w, 0);

        for (uint32_t i = 0; i < (w < 0 ? layout (t)->size : 8); i += 8)
        {
            for (uint32_t j = 0; j < all.n; j++)
                istangled |= all.at[j].at == v + i;

            if (to != v)
                push (&all, (struct spot){ to + i, v + i });
        }
    }

    for (uint32_t i = 0; istangled && i < all.n; i++)
    {
        uint32_t t = temp ();

        emit (j_copy, t, all.at[i].n, 0, 0);
        all.at[i].n = t;
    }

    for (uint32_t i = 0; i < all.n; i++)
        emit (j_copy, all.at[i].at, all.at[i].n, 0, 0);

    vecdrop (&all);
}

/* Return whether block B begins with phis.  */
static bool
hasphis (uint32_t b)
{
    const block_t *x = k.m->blocks.at + b;

    return x->stmts.n && x->stmts.at[0].kind == s_phi;
}

/* Return from the function.  */
static void
finish (const block_t *b)
{
    type_t t = k.m->locals.at[0].type;
    int w = t ? widthof (t) : -1;
    uint64_t size = t ? layout (t)->size : 0;

    uint32_t a = w >= 0 ? b->cond ? word_ (b->cond, w, 0) : localword (0)
                        : wordof (b->cond ? opndspot (b->cond)
                                          : (struct spot){ 0, k.p->slots[0] },
                                  false);

    emit (w >= 0 ? j_result : j_results, 0, a, size, steps ());
}

/* Make the codes of block NUMBER, before block NEXT.  */
static void
makeblock (uint32_t number, uint32_t next)
{
    const block_t *b = k.m->blocks.at + number;

    eachstmt (s, b)
    {
        k.s = s;
        k.used = 0;
        makers[s->kind]();
    }

    k.s = NULL;
    k.used = 0;

    if (b->end == e_goto)
    {
        uint32_t to = b->to[0];

        arrive (number, to);

        /* One that only comes from here needs no step.  */
        if (to != next || k.m->blocks.at[to].from.n != 1)
            emit (j_go, to, 0, 0, steps ());

        return;
    }

    if (b->end != e_if)
    {
        finish (b);

        return;
    }

    uint32_t cond = operand (b->cond), at[2], to = k.labels.n;

    for (int i = 0; i < 2; i++)
        at[i] = hasphis (b->to[i]) ? to++ : b->to[i];

    emit (j_either, at[0], cond, at[1], steps ());

    for (int i = 0; i < 2; i++)
        if (at[i] != b->to[i])
        {
            push (&k.labels, k.codes.n);
            arrive (number, b->to[i]);
            emit (j_go, b->to[i], 0, 0, steps ());
        }
}

/* Find which locals are words, and give all a place.  Parameters come first, as
   who calls writes them, and then the words, as nobody clears them.  */
static void
makeslots (uint32_t nparams)
{
    mir_t *m = k.m;
    uint32_t size = sizeof (struct frame);

    for (uint32_t i = 0; i < m->locals.n; i++)
        k.isword[i] = widthof (m->locals.at[i].type) >= 0;

    eachblock (number, m)
    {
        eachstmt (s, m->blocks.at + number)
        {
            const place_t *p = m->places.at + s->place;

            if (s->place && s->kind != s_dead
                && (!p->n || m->projs.at[p->first].kind != p_deref))
                k.isword[p->local] = false;
        }
    }

    for (uint32_t i = 1; i <= nparams; i++)
        k.p->slots[i] = nextslot (&size, m->locals.at[i].type);

    for (int isword = 1; isword >= 0; isword--)
    {
        k.p->cleared = size;

        for (uint32_t i = 0; i < m->locals.n; i++)
            if ((!i || i > nparams) && k.isword[i] == isword)
                k.p->slots[i] = nextslot (&size, m->locals.at[i].type);
    }

    k.p->poolat = size;
}

void
prepare (inst_t i)
{
    mir_t *m = F (i)->mir;
    struct program *p = take (sizeof *p);

    /* So it takes as many steps as when a program is built.  */
    if (!F (i)->isbetter)
        improve (m);

    p->slots = take (m->locals.n * sizeof *p->slots);
    p->isother = F (i)->decl && !isours (F (i)->decl);
    k.m = m;
    k.p = p;
    k.s = NULL;
    k.codes.n = k.from.n = k.pool.n = k.temps.n = k.labels.n = 0;
    k.since = 0;
    k.isglue = F (i)->form == i_glue;
    k.consts = zeros (m->constants.n, sizeof *k.consts);
    k.isword = zeros (m->locals.n, sizeof *k.isword);
    vecfill (&k.labels, m->blocks.n);
    makeslots (countof (F (i)->params));

    eachblock (number, m)
    {
        k.labels.at[number] = k.codes.n;
        makeblock (number,
                   i_number + 1 < m->order.n ? m->order.at[i_number + 1] : 0);
    }

    p->npool = k.pool.n;
    p->frame = (p->poolat + 8 * p->npool + 63) & ~63u;

    for (uint32_t c = 0; c < k.codes.n; c++)
    {
        struct code *x = k.codes.at + c;

        if (x->isout)
            *(x->op == j_lea ? &x->n : &x->to) += p->frame;

        if (x->op == j_go || x->op == j_either)
            x->to = k.labels.at[x->to];

        if (x->op == j_either)
            x->b = k.labels.at[x->b];
    }

    p->codes = take (k.codes.n * sizeof *p->codes);
    p->from = take (k.codes.n * sizeof *p->from);
    p->pool = take (k.pool.n * sizeof *p->pool);
    memcpy (p->codes, k.codes.at, k.codes.n * sizeof *p->codes);
    memcpy (p->from, k.from.at, k.from.n * sizeof *p->from);
    memcpy (p->pool, k.pool.at, k.pool.n * sizeof *p->pool);
    done (k.consts);
    done (k.isword);
    m->program = p;
}
