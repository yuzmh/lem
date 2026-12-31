/* fun.c - Functions as values, and closures.

   Part of the LEM project, under the MIT License.
   SPDX-License-Identifier: MIT

   A closure is a struct of what it takes from around it, and a function that
   gets this struct behind its parameters.  The body tells how each variable is
   taken, so it comes first: until its end, the variables outside are locals of
   the closure.  Then all places that begin with one get a new beginning.

   If nothing tells the types of the parameters, the first call does, which a
   trial finds.  */

#include "gen/gen.h"
#include <string.h>

/* How a closure takes a variable.  */
enum take
{
    by_copy,
    by_ref,
    by_mut,
    by_move
};

/* A variable from outside.  */
struct taken
{
    uint32_t outer, local;
    uint8_t how;
    bool isown; /* The closure leaves the function, and takes it along.  */
};

struct fun
{
    node_t node; /* 0 for a function with a name.  */
    inst_t inst;
    const char *name;
    uint32_t number; /* Among all.  */
    type_t type;
    struct gen *maker;
    uint8_t how;    /* The largest of its variables.  */
    bool isleaving; /* The function returns it.  */
    vec (struct taken) all;
};

static vec (struct fun *) funs;

#define U(t) (funs.at[T (baseof (t))->value])

/* Return whether the closure CLOSURE is in the value of N, which the function
   in work returns.  What it takes ends with the function, so nobody misses it.
 */
static bool
contains (node_t n, node_t closure, node_t body)
{
    if (n == closure)
        return true;

    if (!n)
        return false;

    const tree_t *x = N (n);
    list_t parts = 0;

    switch (x->kind)
    {
    case n_block:
        return contains (x->b, closure, n);

    case n_with:
        return contains (x->b, closure, body);

    case n_if:
        return contains (x->b, closure, body) || contains (x->c, closure, body);

    case n_match:
        each (a, x->b)
            if (contains (N (a)->c, closure, body))
                return true;

        return false;

    case n_init:
        return contains (x->b, closure, body);

    case n_name:
        /* A variable of the same block that has it.  */
        each (s, body ? N (body)->a : 0)
            if (N (s)->kind == n_let && N (N (s)->a)->kind == n_bind
                && N (N (s)->a)->a == x->a && contains (N (s)->c, closure, 0))
                return true;

        return false;

    case n_call:
    case n_new:
        parts = x->b;
        break;

    case n_tuple:
    case n_array:
        parts = x->a;
        break;
    }

    each (y, parts)
        if (contains (y, closure, body))
            return true;

    return false;
}

/* Return whether a T can own a closure.  */
static bool
isowner (type_t t)
{
    const typeinfo_t *x = T (baseof (t));

    if (x->kind == t_dyn)
        return x->of;

    if (x->kind != t_ref && x->kind != t_fn)
        each (a, x->args)
            if (isowner (a))
                return true;

    return x->kind == t_array && isowner (x->of);
}

/* Return whether the closure N is a part of what the function in work
   returns.  */
static bool
leaves (node_t n)
{
    decl_t d = F (g->inst)->decl;
    type_t t = M->locals.at[0].type;

    /* Without a type, it is `impl Trait` until the first value is there.  */
    if (!d || D (d)->kind != n_fn || (F (g->inst)->result && !isowner (t)))
        return false;

    return contains (itemof (N (D (d)->node)->d, 1), n, 0)
           || (g->returned && contains (g->returned, n, 0));
}

/* Return a new closure for the tree N, or for the function I.  */
static struct fun *
newfun (node_t n, inst_t i)
{
    struct fun *f = take (sizeof *f);
    const char *outer = F (g->inst)->name;

    f->node = n;
    f->inst = i;
    f->maker = g;
    f->isleaving = n && !g->fun && leaves (n);
    f->name
        = i ? print ("{%s}", F (i)->name)
            : print ("%s{%u}", outer ? outer : "constant", learning->nfuns++);
    f->number = funs.n;
    push (&funs, f);

    return f;
}

/* Signatures.  */

/* Return the types of the first N parameters of I and that of its result.  */
static list_t
signwith (inst_t i, uint32_t n)
{
    const instinfo_t *f = F (i);
    uint32_t sign[n + 1];

    for (uint32_t k = 0; k < n; k++)
        sign[k] = itemof (f->params, k);

    sign[n] = f->result;

    return listof (sign, n + 1);
}

/* Return the types of the parameters of T and that of its result, or 0 if it
   cannot be called.  */
list_t
signof (type_t t)
{
    t = baseof (t);

    if (T (t)->kind == t_dyn && T (t)->of)
        t = T (t)->of;

    if (T (t)->kind == t_fn)
        return T (t)->args;

    if (T (t)->kind != t_closure)
        return 0;

    inst_t i = U (t)->inst;

    return signwith (i, countof (F (i)->params) - (U (t)->all.n != 0));
}

/* Return whether something with the signature A can stand for B.  */
static bool
suits (list_t a, list_t b)
{
    uint32_t n = countof (a);

    if (!n || n != countof (b))
        return false;

    for (uint32_t i = 0; i < n; i++)
        if (!isalike (itemof (a, i), itemof (b, i))
            && (i + 1 < n || itemof (a, i) != ty_never))
            return false;

    return true;
}

bool
iscallable (type_t t, type_t as)
{
    return suits (signof (t), T (as)->args);
}

/* The value of a function.  */
static val_t
pointer (inst_t i)
{
    type_t t = typefn (signwith (i, countof (F (i)->params)));

    /* It is called as in C, so C can call it as well.  */
    F (i)->istaken = true;
    M->haslinks = true;
    layout (t);

    return (val_t){ addconst (M,
                              (constant_t){
                                  .type = t, .kind = c_fn, .a = i, .bits = i }),
                    t };
}

/* Return a function that calls I and first checks what I asks for.  */
static inst_t
guarded (inst_t i)
{
    static map_t known;
    uint32_t *at = mapat (&known, i);

    if (!*at)
    {
        inst_t new = *at = insts.n++;

        *F (new) = (instinfo_t){ .name = print ("checked %s", F (i)->name),
                                 .params = F (i)->params,
                                 .result = F (i)->result,
                                 .env = F (i)->env,
                                 .calls = i };
    }

    return *at;
}

/* Return D, for an object of type SELF if this is not 0, as a function whose
   signature is WANT as far as this is known.  */
static inst_t
instfor (decl_t d, type_t self, list_t explicit_, list_t want, uint32_t pos)
{
    const tree_t *x = N (D (d)->node);
    struct fit f = { .d = d, .self = self };
    uint32_t n = countof (x->c);

    if (x->ismacro)
        fail (pos, "a macro is called with `!`");

    needsunsafe (d, "taking", pos);
    needspublic (d, pos);
    mention (d, pos);
    beginfit (&f, explicit_, pos);

    if (countof (want) == n + 1)
    {
        for (uint32_t i = 0; i < n; i++)
            infer (N (itemof (x->c, i))->b, itemof (want, i), d, f.args);

        if (itemof (x->d, 0))
            infer (itemof (x->d, 0), itemof (want, n), d, f.args);
    }

    list_t list = allknown (&f, pos);

    if (!self && D (d)->impl)
        self = envof (d, 0, list).self;

    inst_t i = instof (d, self, list);

    return attrof (D (d)->attrs, "pre") ? guarded (i) : i;
}

val_t
funvalue (decl_t d, type_t self, list_t explicit_, type_t want, uint32_t pos)
{
    want = baseof (want);

    return pointer (instfor (d, self, explicit_,
                             T (want)->kind == t_fn ? T (want)->args : 0, pos));
}

/* Closures.  */

uint32_t
outername (node_t n)
{
    struct fun *f = g->fun;

    if (!f || g->mode)
        return 0;

    /* Look where the closure is made.  */
    struct gen *inner = g;

    g = f->maker;

    uint32_t outer = findname (n);
    local_t l = M->locals.at[outer];

    g = inner;

    if (!outer)
        return 0;

    for (uint32_t i = 0; i < f->all.n; i++)
        if (f->all.at[i].outer == outer)
            return f->all.at[i].local;

    if (!l.type)
        fail (pos_ (n), "`%s` has no value here", textof (l.name));

    uint32_t to = addlocal (M, l.type, l.name, l.pos);

    M->locals.at[to].ismut = l.ismut || l.islate;
    M->locals.at[to].isalias = l.isalias;
    push (&f->all, (struct taken){ outer, to, by_copy, false });

    return to;
}

/* Note that the body does HOW with PLACE.  */
static void
uses (struct fun *f, const mir_t *m, uint32_t place, uint8_t how)
{
    const place_t *p = m->places.at + place;
    struct taken *x = NULL;

    for (uint32_t i = 0; i < f->all.n; i++)
        if (f->all.at[i].local == p->local)
            x = f->all.at + i;

    if (!x)
        return;

    type_t t = m->locals.at[p->local].type;

    /* Behind a shared reference or a pointer, the variable itself is only
       read.  */
    for (uint32_t i = 0; i < p->n; i++)
    {
        proj_t s = m->projs.at[p->first + i];
        const typeinfo_t *y = T (baseof (t));

        if (s.kind == p_deref && (y->kind == t_ptr || !y->ismut))
            how = by_copy;

        t = steptype (t, s);
    }

    if (how == by_copy && !layout (m->locals.at[p->local].type)->iscopy)
        how = by_ref;

    if (how > x->how)
        x->how = how;
}

static void
usesopnd (mir_t *m, opnd_t *o, void *data)
{
    if (kindof (*o) == v_copy || kindof (*o) == v_move)
        uses (data, m, indexof (*o), kindof (*o) == v_move ? by_move : by_copy);
}

/* Find how each variable is taken.  */
static void
findtaken (struct fun *f, mir_t *m)
{
    for (uint32_t b = 1; b < m->blocks.n; b++)
    {
        block_t *x = m->blocks.at + b;

        eachstmt (s, x)
        {
            eachopnd (m, s, usesopnd, f);

            if (s->dst)
                uses (f, m, s->dst, by_mut);

            if (s->place)
                uses (f, m, s->place,
                      s->kind == s_drop || (s->kind == s_ref && s->op)
                          ? by_mut
                          : by_copy);
        }

        usesopnd (m, &x->cond, f);
    }

    for (uint32_t i = 0; i < f->all.n; i++)
    {
        f->all.at[i].isown = f->isleaving && f->all.at[i].how != by_copy;

        if (f->all.at[i].how > f->how)
            f->how = f->all.at[i].how;
    }
}

/* Return the type of the part of a closure for X, a variable of type T.  */
static type_t
takentype (const struct taken *x, type_t t)
{
    return x->isown           ? t
           : x->how == by_ref ? typeref (t, false)
           : x->how == by_mut ? typeref (t, true)
                              : t;
}

/* Let all places in M that begin with a variable from outside begin with the
   closure in the local SELF.  */
static void
replace (struct fun *f, mir_t *m, uint32_t self)
{
    bool isonce = f->how == by_move;
    uint32_t n = m->places.n;

    for (uint32_t i = 1; i < n; i++)
    {
        place_t p = m->places.at[i];
        const struct taken *x = NULL;
        uint32_t k = 0;

        for (; k < f->all.n && !x; k++)
            if (f->all.at[k].local == p.local)
                x = f->all.at + k;

        bool isref = x && !x->isown && (x->how == by_ref || x->how == by_mut);

        if (!x || (isonce && !isref))
            continue;

        uint32_t first = m->projs.n;

        if (!isonce)
            push (&m->projs, (proj_t){ p_deref, 0 });

        push (&m->projs, (proj_t){ p_field, k - 1 });

        if (isref)
            push (&m->projs, (proj_t){ p_deref, 0 });

        for (uint32_t s = 0; s < p.n; s++)
        {
            proj_t old = m->projs.at[p.first + s];

            push (&m->projs, old);
        }

        p.local = self;
        p.first = first;
        p.n = m->projs.n - first;
        m->places.at[i] = p;
    }

    if (!isonce)
        return;

    /* It is taken apart at the beginning, and what is left ends with it.  */
    stmts_t begin = { 0 };

    m->locals.at[self].isapart = true;

    for (uint32_t k = 0; k < f->all.n; k++)
    {
        const struct taken *x = f->all.at + k;

        if (!x->isown && (x->how == by_ref || x->how == by_mut))
            continue;

        type_t t = m->locals.at[x->local].type;
        uint32_t from = addstep (m, addplace (m, self), p_field, k, t);
        bool isdrop = layout (t)->isdrop && !m->locals.at[x->local].isapart;
        uint32_t pos = m->locals.at[x->local].pos;

        push (&begin, (stmt_t){ .kind = s_use,
                                .pos = pos,
                                .dst = addplace (m, x->local),
                                .a = opnd (layout (t)->iscopy ? v_copy : v_move,
                                           from) });

        for (uint32_t b = 1; b < m->blocks.n; b++)
        {
            if (m->blocks.at[b].end != e_return)
                continue;

            if (isdrop)
                push (&m->blocks.at[b].stmts,
                      (stmt_t){ .kind = s_drop,
                                .pos = pos,
                                .place = addplace (m, x->local) });

            if (m->locals.at[x->local].isborrowed)
                push (&m->blocks.at[b].stmts,
                      (stmt_t){ .kind = s_dead,
                                .pos = pos,
                                .place = addplace (m, x->local) });
        }
    }

    block_t *first = m->blocks.at + 1;

    for (uint32_t j = 0; j < first->stmts.n; j++)
        push (&begin, first->stmts.at[j]);

    vecdrop (&first->stmts);
    first->stmts.at = begin.at;
    first->stmts.n = begin.n;
    first->stmts.cap = begin.cap;
}

/* Give F its type, whose parts are PARTS.  It is the same in each trial, as
   others can be made of it.  */
static void
typeas (struct fun *f, list_t parts)
{
    uint32_t *at = mapat (&learning->funs, f->node);

    /* Nobody needs the one of the trial before.  */
    if (*at)
        F (U (*at)->inst)->state = st_bad;

    *at = f->type = typefun (symof (f->name), f->number, parts, *at);
}

/* Make the function of F for these types, and the closure itself.  */
static val_t
finishfun (struct fun *f, const type_t *params, type_t result, uint32_t pos)
{
    const tree_t *x = N (f->node);
    uint32_t n = countof (x->a), all[n + 2];

    if (x->b)
        result = resolve (x->b, &g->env);

    for (uint32_t i = 0; i < n; i++)
    {
        all[i] = kept (params[i]);

        uint8_t kind = T (all[i])->kind;

        if (isunsized (kind) || kind == t_value)
            fail (pos, "a parameter needs a known size");
    }

    inst_t i = insts.n++;

    *F (i) = (instinfo_t){ .name = f->name,
                           .env = g->env,
                           .expr = f->node,
                           .isfun = true,
                           .inlining = in_hint,
                           .state = st_work };

    uint32_t granted = g->granted;

    begin (i, g->env, result);
    g->fun = f;
    g->granted = granted;

    uint32_t self = 0;

    for (uint32_t k = 0; k <= n; k++)
    {
        self = addlocal (M, k < n ? all[k] : ty_unit, 0, pos);
        M->locals.at[self].isparam = k < n;
    }

    for (uint32_t k = 0; k < n; k++)
    {
        node_t p = N (itemof (x->a, k))->a;
        local_t *l = M->locals.at + k + 1;

        push (&g->owned, k + 1);
        l->pos = pos_ (p);

        if (N (p)->kind == n_bind)
        {
            l->name = N (p)->a;
            l->ismut = N (p)->op;
            bindname (N (p)->a, N (p)->mark, k + 1);
            continue;
        }

        if (!iscertain (p, all[k]))
            fail (pos_ (p), "this pattern does not cover all values");

        bool ismoved = ismoving (p, all[k]);

        l->isapart = ismoved;
        bindall (p, placeof (k + 1), ismoved);
    }

    node_t body = x->c;

    val_t v_;

    /* What calls it may tell the types that the body needs.  */
    if (!learning->isprobing)
        leavewith (expr (body, result), pos_ (body));
    else if (try_ (body, result, &v_))
        leavewith (v_, pos_ (body));
    else if (!result)
        later (f->node, M->locals.at[0].type = typelater ());

    if (!M->locals.at[0].type)
        M->locals.at[0].type = ty_never;

    closetypes ();

    mir_t *m = M;

    finish ();
    result = m->locals.at[0].type;
    findtaken (f, m);

    uint32_t parts[f->all.n + 1];
    val_t v[f->all.n + 1];

    for (uint32_t k = 0; k < f->all.n; k++)
        parts[k]
            = takentype (f->all.at + k, m->locals.at[f->all.at[k].local].type);

    typeas (f, listof (parts, f->all.n));

    if (f->all.n)
    {
        type_t t
            = f->how == by_move ? f->type : typeref (f->type, f->how == by_mut);

        m->locals.at[self].type = t;
        m->locals.at[self].isparam = true;
        replace (f, m, self);
        all[n] = t;
    }

    F (i)->mir = m;
    F (i)->params = listof (all, n + (f->all.n != 0));
    F (i)->result = result;
    F (i)->state = st_new;
    f->inst = i;

    for (uint32_t k = 0; k < f->all.n; k++)
    {
        uint32_t p = placeof (f->all.at[k].outer);

        v[k] = f->all.at[k].how == by_copy
                   ? (val_t){ opnd (v_copy, p), parts[k] }
               : f->all.at[k].how == by_move || f->all.at[k].isown
                   ? loadfrom (p, pos)
                   : refto (p, f->all.at[k].how == by_mut, pos);
    }

    uint32_t l = temp (f->type, pos);

    makein (l, 0, v, f->all.n, pos);

    return (val_t){ opnd (v_move, placeof (l)), f->type };
}

/* Return the types that `-> impl fn(A) -> B` of the function in work tells,
   or 0.  */
static list_t
announced (void)
{
    const instinfo_t *f = F (g->inst);

    if (f->result || !f->decl)
        return 0;

    node_t result = itemof (N (D (f->decl)->node)->d, 0);

    each (b, N (result)->a)
        if (N (b)->kind == n_sign)
            return T (resolve (b, &g->env))->args;

    return 0;
}

val_t
closure (node_t n, list_t want, uint32_t pos)
{
    const tree_t *x = N (n);
    uint32_t count = countof (x->a), params[count + 1];

    if (g->mode)
        fail (pos, "a condition has no closures");

    struct fun *f = newfun (n, 0);

    if (!want && f->isleaving)
        want = announced ();

    if (want && countof (want) != count + 1)
        fail (pos, "%u parameters are wanted here, and not %u",
              countof (want) - 1, count);

    each (p, x->a)
    {
        const tree_t *y = N (p);

        params[i_p] = y->b   ? resolve (y->b, &g->env)
                      : want ? itemof (want, i_p)
                             : 0;

        if (!params[i_p] && !(params[i_p] = learned (p)))
        {
            if (learning->isfinal)
                fail (pos, "nothing tells the types of the parameters of this "
                           "closure");

            later (p, params[i_p] = typelater ());
        }
    }

    return finishfun (f, params, want ? itemof (want, count) : 0, pos);
}

/* Values where a function is wanted.  */

bool
isfunction (node_t n)
{
    const tree_t *x = N (n);
    sym_t rest;

    if (x->kind == n_closure)
        return true;

    if (x->kind != n_name)
        return false;

    decl_t d = findname (n) ? 0 : pathof (n, &g->env, &rest, NULL);

    return d && !rest && D (d)->kind == n_fn;
}

val_t
function (node_t n, list_t want, bool isitem)
{
    const tree_t *x = N (n);
    uint32_t pos = x->pos;

    if (x->kind == n_closure)
        return closure (n, want, pos);

    sym_t rest = 0;
    decl_t d = x->kind != n_name || findname (n)
                   ? 0
                   : pathof (n, &g->env, &rest, NULL);

    if (!d || rest || D (d)->kind != n_fn)
        return expr (n, 0);

    /* A type of its own tells which function is called.  */
    inst_t i = instfor (d, 0, x->b, want, pos);

    if (!isitem)
        return pointer (i);

    static map_t known;
    uint32_t *at = mapat (&known, i);

    if (!*at)
    {
        struct fun *f = newfun (0, i);

        *at = f->type = typefun (symof (f->name), f->number, 0, 0);
    }

    return make (*at, 0, NULL, 0, pos);
}

bool
tofn (val_t *v, type_t want)
{
    if (T (v->t)->kind != t_closure)
        return false;

    struct fun *f = U (v->t);

    if (f->all.n || !iscallable (v->t, want))
        return false;

    *v = pointer (f->inst);

    /* A function that never returns can stand for any.  */
    M->constants.at[indexof (v->o)].type = want;
    v->t = want;

    return true;
}

/* Calls.  */

void
passall (list_t args, const type_t *types_, val_t *v)
{
    uint32_t n = countof (args);

    for (uint32_t i = 0; i < n; i++)
    {
        node_t a = itemof (args, i);

        v[i] = expr (a, types_[i]);
        v[i] = coerce (v[i], types_[i], pos_ (a));
        v[i] = holdbefore (v[i], &itemof (args, i + 1), n - i - 1, pos_ (a));
    }
}

val_t
indirect (opnd_t what, bool isobject, val_t *v, uint32_t count, type_t result,
          uint32_t pos)
{
    if (g->mode)
        fail (pos, "a condition only calls functions that it knows");

    stmt_t s = {
        .kind = s_call, .op = isobject, .a = what, .list = operands (v, count)
    };
    uint32_t l = addcall (s, result, pos);

    return l ? loadfrom (placeof (l), pos) : (val_t){ 0, result };
}

val_t
callvalue (uint32_t p, list_t args, uint32_t pos)
{
    while (T (baseof (placetype (p)))->kind == t_ref)
        p = deref (p);

    type_t t = baseof (placetype (p));

    /* What an owner has in it.  */
    while (T (t)->kind == t_struct)
    {
        uint32_t inner = through (p, pos);

        if (!inner)
            break;

        p = derefall (inner);
        t = baseof (placetype (p));
    }

    uint32_t n = countof (args), types_[n + 1];
    val_t v[n + 2];

    list_t sign = signof (t);

    if (!sign)
        fail (pos, "a `%s` cannot be called", typetext (t));

    if (countof (sign) != n + 1)
        fail (pos, "this function has %u parameters, and not %u",
              countof (sign) - 1, n);

    for (uint32_t i = 0; i < n; i++)
        types_[i] = itemof (sign, i);

    passall (args, types_, v);

    if (T (t)->kind == t_fn)
        return indirect (opnd (v_copy, p), false, v, n, itemof (sign, n), pos);

    if (T (t)->kind == t_dyn)
    {
        /* The object comes first.  */
        uint32_t all[n + 2];
        val_t w[n + 1];

        w[0] = refto (p, false, pos);
        all[0] = w[0].t;

        for (uint32_t i = 0; i < n; i++)
        {
            w[i + 1] = v[i];
            all[i + 1] = types_[i];
        }

        all[n + 1] = itemof (sign, n);

        type_t shape = typefn (listof (all, n + 2));

        layout (shape);

        return indirect (addbits (M, shape, 0), true, w, n + 1, all[n + 1],
                         pos);
    }

    struct fun *f = U (t);

    if (f->all.n)
    {
        bool ismut = f->how == by_mut;

        /* The variable of a closure is not what changes, so it needs no
           `mut`.  */
        if (ismut && M->places.at[p].n)
            needsmut (p, pos);

        v[n] = f->how == by_move ? loadfrom (p, pos) : refto (p, ismut, pos);
        n++;
    }

    return callinst (f->inst, v, n, pos);
}

void
callthrough (inst_t i)
{
    instinfo_t *f = F (i);
    uint32_t n = countof (f->params), count = 0;
    type_t t = f->object;
    val_t v[n + 1];

    begin (i, f->env, f->result);

    each (p, f->params)
        M->locals.at[addlocal (M, p, 0, 0)].isparam = true;

    for (uint32_t k = 1; k < n; k++)
        v[count++] = loadfrom (placeof (k + 1), 0);

    if (T (t)->kind == t_fn)
    {
        opnd_t what = opnd (v_copy, deref (placeof (1)));

        leavewith (indirect (what, false, v, count, f->result, 0), 0);

        return;
    }

    /* A closure gets itself last, if there is something in it.  */
    if (U (t)->all.n)
        v[count++] = loadfrom (placeof (1), 0);

    leavewith (callinst (U (t)->inst, v, count, 0), 0);
}

bool
changes (type_t t)
{
    return T (t)->kind == t_closure && U (t)->how >= by_mut;
}
