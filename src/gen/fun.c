/* fun.c - Functions as values, closures, and objects of a trait.

   Part of the LEM project, under the MIT License.
   SPDX-License-Identifier: MIT

   A closure is a struct of what it takes from around it, and a function that
   gets this struct behind its parameters.  The body tells how each variable is
   taken, so it comes first: until its end, the variables outside are locals of
   the closure.  Then all places that begin with one get a new beginning.

   If nothing tells the types of the parameters, the first call does.  Until
   then, an empty block waits where the closure is made.  */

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
    inst_t inst; /* 0 until the types are known.  */
    type_t type;
    struct gen *maker;
    uint32_t block;         /* Where it is made.  */
    uint32_t local;         /* What it becomes there.  */
    uint32_t nvars, hidden; /* The names that it sees.  */
    uint32_t granted;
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
    const char *name
        = i ? print ("{%s}", F (i)->name)
            : print ("%s{%u}", outer ? outer : "constant", g->nfuns++);

    f->node = n;
    f->inst = i;
    f->maker = g;
    f->nvars = g->vars.n;
    f->hidden = g->hidden;
    f->granted = g->granted;
    f->isleaving = n && !g->fun && leaves (n);
    f->type = typefun (symof (name), funs.n, i != 0);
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

    if (T (t)->kind != t_closure || !U (t)->inst)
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
        if (itemof (a, i) != itemof (b, i)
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

    /* Look where the closure was made.  */
    struct gen *inner = g;
    uint32_t nvars = f->maker->vars.n, hidden = f->maker->hidden;

    g = f->maker;
    g->vars.n = f->nvars;
    g->hidden = f->hidden;

    uint32_t outer = findname (n);
    local_t l = M->locals.at[outer];

    g->vars.n = nvars;
    g->hidden = hidden;
    g = inner;

    if (!outer)
        return 0;

    for (uint32_t i = 0; i < f->all.n; i++)
        if (f->all.at[i].outer == outer)
            return f->all.at[i].local;

    if (!l.type)
        fail (pos_ (n), "`%s` has no value here", textof (l.name));

    fixed (l.type);

    uint32_t to = addlocal (M, l.type, l.name, l.pos);

    M->locals.at[to].ismut = l.ismut || l.islate;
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

/* Make the function of F for these types, and the closure itself.  */
static void
finishfun (struct fun *f, const type_t *params, type_t result, uint32_t pos)
{
    const tree_t *x = N (f->node);
    uint32_t n = countof (x->a), all[n + 2];
    struct gen *before = g;

    /* The body belongs to where the closure is, and not to its first call.  */
    g = f->maker;

    if (x->b)
        result = resolve (x->b, &g->env);

    for (uint32_t i = 0; i < n; i++)
    {
        all[i] = fixed (params[i]);

        uint8_t kind = T (all[i])->kind;

        if (isunsized (kind) || kind == t_value)
            fail (pos, "a parameter needs a known size");
    }

    inst_t i = insts.n++;

    *F (i) = (instinfo_t){ .name = textof (T (f->type)->of),
                           .env = g->env,
                           .expr = f->node,
                           .isfun = true,
                           .inlining = in_hint,
                           .state = st_work };
    begin (i, g->env, result);
    g->fun = f;
    g->granted = f->granted;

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

    leavewith (expr (body, result), pos_ (body));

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

    closetype (f->type, listof (parts, f->all.n));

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

    /* Now fill the block that waits for this.  */
    uint32_t cur = g->cur;

    g->cur = f->block;

    for (uint32_t k = 0; k < f->all.n; k++)
    {
        uint32_t p = placeof (f->all.at[k].outer);

        v[k] = f->all.at[k].how == by_copy
                   ? (val_t){ opnd (v_copy, p), parts[k] }
               : f->all.at[k].how == by_move || f->all.at[k].isown
                   ? loadfrom (p, pos)
                   : refto (p, f->all.at[k].how == by_mut, pos);
    }

    makein (f->local, 0, v, f->all.n, pos);
    g->cur = cur;
    g = before;
}

/* Set PARAMS to the types of the parameters FROM of a closure, as the program
   or else WANT tells them.  Return whether all are known.  */
static bool
paramsof (list_t from, list_t want, const env_t *e, uint32_t *params,
          uint32_t pos)
{
    uint32_t count = countof (from);
    bool isknown = true;

    if (want && countof (want) != count + 1)
        fail (pos, "%u parameters are wanted here, and not %u",
              countof (want) - 1, count);

    for (uint32_t i = 0; i < count; i++)
    {
        node_t t = N (itemof (from, i))->b;

        params[i] = t ? resolve (t, e) : want ? itemof (want, i) : 0;
        isknown &= params[i] != 0;
    }

    return isknown;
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

    bool isknown = paramsof (x->a, want, &g->env, params, pos);

    f->local = temp (f->type, pos);
    f->block = addblock (M);
    jump (f->block);

    uint32_t next = addblock (M);

    g->cur = f->block;
    jump (next);
    g->cur = next;
    g->haswaiting |= !isknown;

    if (isknown)
        finishfun (f, params, want ? itemof (want, count) : 0, pos);

    return (val_t){ opnd (v_move, placeof (f->local)), f->type };
}

/* Values where a function is wanted.  */

/* Return whether T is a closure whose types are not known yet.  */
static bool
iswaiting (type_t t)
{
    return T (t)->kind == t_closure && !U (t)->inst;
}

bool
isfunction (node_t n)
{
    const tree_t *x = N (n);
    sym_t rest;

    if (x->kind == n_closure)
        return true;

    if (x->kind != n_name)
        return false;

    uint32_t l = findname (n);

    if (l)
        return iswaiting (M->locals.at[l].type);

    decl_t d = pathof (n, &g->env, &rest, NULL);

    return d && !rest && D (d)->kind == n_fn;
}

/* Give the waiting closure F the types in WANT.  */
static void
settlefun (struct fun *f, list_t want, uint32_t pos)
{
    list_t from = N (f->node)->a;
    uint32_t count = countof (from), params[count + 1];

    if (!paramsof (from, want, &f->maker->env, params, pos))
        fail (pos, "nothing tells the types of the parameters of this closure");

    finishfun (f, params, itemof (want, count), pos_ (f->node));
}

val_t
function (node_t n, list_t want, bool isitem)
{
    const tree_t *x = N (n);
    uint32_t pos = x->pos;

    if (x->kind == n_closure)
        return closure (n, want, pos);

    uint32_t l = x->kind == n_name ? findname (n) : 0;

    if (l && iswaiting (M->locals.at[l].type))
        settlefun (U (M->locals.at[l].type), want, pos);

    sym_t rest = 0;
    decl_t d = l || x->kind != n_name ? 0 : pathof (n, &g->env, &rest, NULL);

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

        closetype (f->type, 0);
        *at = f->type;
    }

    return make (*at, 0, NULL, 0, pos);
}

bool
tofn (val_t *v, type_t want, uint32_t pos)
{
    if (T (v->t)->kind != t_closure)
        return false;

    struct fun *f = U (v->t);

    if (!f->inst)
        settlefun (f, T (want)->args, pos);

    if (f->all.n || !iscallable (v->t, want))
        return false;

    *v = pointer (f->inst);

    /* A function that never returns can stand for any.  */
    M->constants.at[indexof (v->o)].type = want;
    v->t = want;

    return true;
}

/* Calls.  */

/* Return the values of ARGS for a call with the signature SIGN, or with
   any types for a waiting closure.  */
static void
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

/* Call what S says with V, where RESULT is the type of the result.  */
static val_t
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

    memset (types_, 0, sizeof types_);

    if (iswaiting (t))
    {
        struct fun *f = U (t);
        list_t params = N (f->node)->a;

        if (countof (params) != n)
            fail (pos, "this closure has %u parameters, and not %u",
                  countof (params), n);

        paramsof (params, 0, &f->maker->env, types_, pos);
        passall (args, types_, v);

        for (uint32_t i = 0; i < n; i++)
            types_[i] = v[i].t = fixed (v[i].t);

        finishfun (f, types_, 0, pos_ (f->node));
    }
    else
    {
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
            return indirect (opnd (v_copy, p), false, v, n, itemof (sign, n),
                             pos);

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

/* Objects.  */

__typeof__ (tables) tables;

/* Return whether the type N has the type Self somewhere.  */
static bool
hasself (node_t n)
{
    const tree_t *x = N (n);

    if (!n)
        return false;

    switch (x->kind)
    {
    case n_name:
        if (!x->c && !strcmp (textof (x->a), "Self"))
            return true;

        each (a, x->b)
            if (hasself (a))
                return true;

        return false;

    case n_ref:
    case n_ptr:
    case n_slice:
    case n_repeat:
        return hasself (x->a);

    case n_tuple:
    case n_sign:
        each (a, x->a)
            if (hasself (a))
                return true;
    }

    return false;
}

/* Return whether an object can call the function N of a trait.  */
static bool
isfordyn (node_t n)
{
    const tree_t *x = N (n);

    if (x->kind != n_fn || !countof (x->c) || countof (x->b))
        return false;

    each (p, x->c)
    {
        const tree_t *y = N (p);

        if (i_p ? hasself (y->b)
                : strcmp (textof (y->a), "self") || N (y->b)->kind != n_ref)
            return false;
    }

    node_t result = itemof (x->d, 0);

    return !result || (N (result)->kind != n_some && !hasself (result));
}

/* A trait with its arguments, whose items an object has.  */
struct part
{
    decl_t trait;
    list_t args;
};

typedef vec (struct part) parts_t;

/* Add TRAIT<ARGS> to ALL, and then the traits that it needs.  */
static void
addparts (parts_t *all, decl_t trait, list_t args)
{
    env_t e = { .mod = D (trait)->mod,
                .names = D (trait)->generics,
                .args = args,
                .feats = D (trait)->feats };

    for (uint32_t i = 0; i < all->n; i++)
        if (typedyn (all->at[i].trait, all->at[i].args)
            == typedyn (trait, args))
            return;

    push (all, (struct part){ trait, args });

    each (s, N (D (trait)->node)->d)
    {
        sym_t rest;
        decl_t to = pathof (s, &e, &rest, NULL);

        if (to && !rest && D (to)->kind == n_trait && to != roleof (r_copy))
            addparts (all, to, boundargs (s, to, &e));
    }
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

/* Return the function that calls a T, a closure or a function, which is behind
   the first parameter, like SIGN.  */
static inst_t
throughof (type_t t, type_t sign)
{
    static map_t known;
    uint32_t *at = mapat (&known, (uint64_t)t << 32 | sign);

    if (*at)
        return *at;

    inst_t i = *at = insts.n++;
    list_t parts = T (sign)->args;
    uint32_t n = countof (parts), params[n];

    params[0] = typeref (t, false);

    for (uint32_t k = 1; k < n; k++)
        params[k] = itemof (parts, k - 1);

    *F (i) = (instinfo_t){
        .name = print ("<%s as %s>", typetext (t), typetext (sign)),
        .params = listof (params, n),
        .result = itemof (parts, n - 1),
        .env = g->env,
        .object = t,
        .istaken = true,
    };

    return i;
}

/* Return whether a T can be the object AS.  A closure without types gets those
   of AS.  */
static bool
isobject (type_t t, type_t as, uint32_t pos)
{
    const typeinfo_t *x = T (as);

    if (!x->of)
        return implements (t, x->decl, x->args);

    if (T (t)->kind == t_closure && !U (t)->inst)
        settlefun (U (t), T (x->of)->args, pos);

    if (!iscallable (t, x->of))
        return false;

    if (T (t)->kind == t_closure && U (t)->how >= by_mut)
        fail (pos,
              "this closure changes what it uses, or can only be called "
              "once, so it is no `%s`",
              typetext (as));

    return true;
}

/* Return the table of the functions that T has for the object type AS.  */
static uint32_t
tableof (type_t t, type_t as)
{
    static map_t known;
    uint32_t *at = mapat (&known, (uint64_t)t << 32 | as);

    if (*at)
        return *at;

    uint32_t i = *at = tables.n++;
    parts_t parts = { 0 };
    nums_t list = { 0 };

    if (T (as)->of)
        push (&list, throughof (t, T (as)->of));
    else
        addparts (&parts, T (as)->decl, T (as)->args);

    for (uint32_t k = 0; k < parts.n; k++)
        each (x, N (D (parts.at[k].trait)->node)->c)
        {
            inst_t fn = 0;

            if (isfordyn (x))
            {
                decl_t d = methodin (t, parts.at[k].trait, parts.at[k].args,
                                     N (x)->a);
                struct fit f = { .d = d, .self = t };

                beginfit (&f, 0, 0);
                fn = instof (d, t, allknown (&f, N (x)->pos));
                F (fn)->istaken = true;
            }

            push (&list, fn);
        }

    inst_t end = layout (t)->isdrop ? glueof (t) : 0;

    if (end)
        F (end)->istaken = true;

    tables.at[i] = (table_t){ t, as, listof (list.at, list.n), end };
    vecdrop (&list);
    vecdrop (&parts);

    return i;
}

/* Return the pointer or the reference V to a value as a WANT, one to an
   object.  */
static val_t
withtable (val_t v, type_t want, uint32_t pos)
{
    type_t of = T (v.t)->of, as = T (want)->of;
    constant_t c = { .type = ty_usize, .kind = c_table };

    c.bits = c.a = tableof (of, as);
    M->haslinks = true;

    val_t parts[] = { v, { addconst (M, c), ty_usize } };

    return make (want, 0, parts, 2, pos);
}

bool
toobject (val_t *v, type_t want, uint32_t pos)
{
    type_t from = T (v->t)->of, as = T (want)->of;

    if (T (as)->kind != t_dyn || isfat (v->t))
        return false;

    if (!isobject (from, as, pos))
        fail (pos,
              T (as)->of ? "`%s` is no `%s`"
                         : "`%s` has no impl of the trait `%s`",
              typetext (from), typetext (as) + strlen ("dyn "));

    *v = withtable (*v, want, pos);

    return true;
}

bool
toowner (val_t *v, type_t want, uint32_t pos)
{
    const typeinfo_t *from = T (v->t), *to = T (want);
    type_t of = 0, as = 0;

    if (!attrof (D (from->decl)->attrs, "dyn"))
        return false;

    each (a, to->args)
    {
        type_t old = itemof (from->args, i_a);

        if (a == old)
            continue;

        if (as || T (a)->kind != t_dyn || T (old)->kind == t_dyn)
            return false;

        of = old;
        as = a;
    }

    if (!isobject (of, as, pos))
        fail (pos,
              T (as)->of ? "`%s` is no `%s`"
                         : "`%s` has no impl of the trait `%s`",
              typetext (of), typetext (as) + strlen ("dyn "));

    /* The new one has all parts of the old one, which does not end.  */
    uint32_t l = keep (*v, pos), n = countof (layout (want)->fields);
    val_t parts[n + 1];

    M->locals.at[l].isapart = true;

    each (f, layout (want)->fields)
    {
        type_t old = itemof (layout (from - types.at)->fields, i_f);
        uint32_t p = stepto (placeof (l), p_field, i_f, old);

        parts[i_f] = isempty (old) ? (val_t){ 0, old } : loadfrom (p, pos);

        if (f == old)
            continue;

        if (T (f)->kind != t_ptr || T (f)->of != as || T (old)->of != of)
            fail (pos,
                  "`%s` cannot own an object, as its field `%s` is no "
                  "pointer to it",
                  typetext (want), partname (want, -1, i_f));

        parts[i_f] = withtable (parts[i_f], f, pos);
    }

    *v = make (want, 0, parts, n, pos);

    return true;
}

val_t
tableword (uint32_t p, uint32_t i, uint32_t pos)
{
    val_t at = castto (lengthof (p, pos), typeptr (ty_usize, false), pos);
    val_t n = number (ty_usize, i);

    at = give ((stmt_t){ .kind = s_offset, .a = at.o, .b = n.o }, at.t, pos);

    uint32_t from
        = deref (M->places.at[indexof (at.o)].n ? placeof (keep (at, pos))
                                                : indexof (at.o));

    return loadfrom (from, pos);
}

void
dropobject (val_t at, uint32_t pos)
{
    uint32_t object = placeof (keep (at, pos));
    uint32_t yes = addblock (M), end = addblock (M);
    val_t f = { opnd (v_copy,
                      placeof (keep (tableword (deref (object), 0, pos), pos))),
                ty_usize };

    branch (operate (o_ne, f, number (ty_usize, 0), ty_bool, pos), yes, end);
    g->cur = yes;
    at = castto ((val_t){ opnd (v_copy, object), at.t }, typeptr (ty_u8, true),
                 pos);

    uint32_t sign[] = { at.t, ty_unit };
    type_t shape = typefn (listof (sign, 2));

    layout (shape);
    indirect (castto (f, shape, pos).o, false, &at, 1, ty_unit, pos);
    jump (end);
    g->cur = end;
}

val_t
callobject (uint32_t p, sym_t name, list_t args, uint32_t pos)
{
    type_t t = baseof (placetype (p));
    uint32_t k = 0, n = countof (args) + 1;
    parts_t parts = { 0 };
    struct part from = { 0 };
    node_t f = 0;

    if (T (t)->decl)
        addparts (&parts, T (t)->decl, T (t)->args);

    for (uint32_t i = 0; i < parts.n && !f; i++)
        each (x, N (D (parts.at[i].trait)->node)->c)
        {
            if (N (x)->a == name && N (x)->kind == n_fn)
            {
                f = x;
                from = parts.at[i];
                break;
            }

            k++;
        }

    vecdrop (&parts);

    if (!f)
        fail (pos, "`%s` has no function `%s`", typetext (t), textof (name));

    decl_t trait = from.trait;
    const tree_t *x = N (f);
    env_t e = { .mod = D (trait)->mod,
                .self = t,
                .names = D (trait)->generics,
                .args = from.args,
                .feats = D (trait)->feats };
    uint32_t sign[n + 1], locals[n + 1];
    val_t v[n + 1];
    list_t attrs = x->attrs;
    node_t cap = attrof (attrs, "unsafe");

    if (!isfordyn (f))
        fail (pos,
              "an object cannot call `%s`: it needs `&self`, no names in "
              "<>, and no other `Self`",
              textof (name));

    if (countof (x->c) != n)
        fail (pos, "`%s` has %u parameters, and not %u", textof (name),
              countof (x->c) - 1, n - 1);

    if (cap)
        needscap (featset (cap), print ("calling `%s`", textof (name)), pos);

    for (uint32_t i = 0; i < n; i++)
        sign[i] = resolve (N (itemof (x->c, i))->b, &e);

    sign[n] = itemof (x->d, 0) ? resolve (itemof (x->d, 0), &e) : ty_unit;
    passall (args, sign + 1, v + 1);

    if (T (sign[0])->ismut)
        needsmut (p, pos);

    v[0] = refto (p, T (sign[0])->ismut, pos);

    if (attrof (attrs, "pre"))
    {
        for (uint32_t i = 0; i < n; i++)
        {
            if (isempty (v[i].t))
                continue;

            locals[i] = keep (v[i], pos);
            v[i].o = opnd (kindof (v[i].o) == v_move ? v_move : v_copy,
                           placeof (locals[i]));
        }

        struct outside o = inside (e, 1, y_pre, pos);

        each (q, x->c)
            bindname (N (q)->a, 0, locals[i_q]);
        requireall (attrs, "pre");
        back (o);
    }

    type_t shape = typefn (listof (sign, n + 1));

    layout (shape);

    return indirect (addbits (M, shape, k), true, v, n, sign[n], pos);
}

/* Go on with what waits.  */

void
closefuns (void)
{
    if (!g->haswaiting)
        return;

    closelater ();

    for (uint32_t i = 0; i < M->locals.n; i++)
        if (iswaiting (real (M->locals.at[i].type)))
            fail (M->locals.at[i].pos,
                  "nothing tells the types of the parameters of this closure");

    /* A scope that ended before did not know what there is to drop.  */
    for (uint32_t b = 1; b < M->blocks.n; b++)
        for (uint32_t j = 0; j < M->blocks.at[b].stmts.n; j++)
        {
            stmt_t *s = M->blocks.at[b].stmts.at + j;

            if (s->kind == s_drop && !layout (placetype (s->place))->isdrop)
                s->kind = s_none;
        }
}
