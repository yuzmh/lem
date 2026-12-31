/* flow.c - Statements, loops and branches.

   Part of the Melo project, under the MIT License.
   SPDX-License-Identifier: MIT.  */

#include "gen/gen.h"
#include <string.h>

/* Statements and blocks.  */

/* Declare the names of the let N, whose value is a T if this is not 0, or run
   its `else`, which has to leave.  */
static void
letelse (node_t n, type_t t)
{
    const tree_t *x = N (n);
    uint32_t p = t ? inplace (exprto (x->c, t), x->pos) : place (x->c);
    uint32_t no = addblock (M);

    test (x->a, again (p), no);

    uint32_t yes = g->cur;

    g->cur = no;

    if (block (x->d, 0).t != ty_never)
        fail (pos_ (x->d), "this has to leave, as with `return` or `break`");

    M->blocks.at[g->cur].end = e_stop;
    g->cur = yes;
    takeapart (x->a, p, x->pos);
}

/* Declare the names of the let N.  */
static void
declare (node_t n)
{
    const tree_t *x = N (n), *y = N (x->a);
    type_t t = x->b ? resolve (x->b, &g->env) : 0;

    if (!x->c)
    {
        if (y->kind != n_bind)
            fail (x->pos, "a pattern needs a value");

        uint32_t l = temp (t, x->pos), p = placeof (l);

        M->locals.at[l].name = y->a;
        M->locals.at[l].ismut = y->op;
        M->locals.at[l].islate = true;
        put (s_dead, x->pos)->place = p;
        bindname (y->a, y->mark, l);

        return;
    }

    if (x->d)
    {
        letelse (n, t);
        return;
    }

    val_t v = t ? exprto (x->c, t) : expr (x->c, 0);

    if (v.t == ty_never)
        v = (val_t){ 0, t ? t : ty_unit };

    if (y->kind == n_bind)
    {
        /* A value that nobody else can name becomes the variable.  */
        uint32_t l = 0;

        if (v.o && kindof (v.o) != v_const && istemp (indexof (v.o)))
            l = M->places.at[indexof (v.o)].local;

        if (!l || M->locals.at[l].isborrowed || M->locals.at[l].type != v.t)
        {
            l = temp (v.t, x->pos);
            storeto (placeof (l), v, x->pos);
        }

        M->locals.at[l].name = y->a;
        M->locals.at[l].pos = y->pos;
        M->locals.at[l].ismut = y->op;
        bindname (y->a, y->mark, l);

        return;
    }

    if (!iscertain (x->a, v.t))
        fail (y->pos, "this pattern does not cover all values; use `else` or "
                      "`if let`");

    uint32_t l = keep (v, x->pos);
    bool ismoved = ismoving (x->a, v.t);

    M->locals.at[l].isapart = ismoved;
    bindall (x->a, placeof (l), ismoved);
}

void
let (node_t n)
{
    uint32_t vars = g->vars.n, first = g->owned.n, kept = first;
    bool is = false;

    declare (n);

    for (uint32_t i = vars; i < g->vars.n; i++)
    {
        type_t t = M->locals.at[g->vars.at[i].local].type;

        /* The type is not known yet if a value comes later.  */
        is |= !t || T (baseof (t))->kind == t_ptr || borrowing (t);
    }

    /* A name can refer to what the statement made: then this stays, too.  */
    if (is)
        return;

    for (uint32_t i = first; i < g->owned.n; i++)
    {
        uint32_t l = g->owned.at[i], v = vars;

        while (v < g->vars.n && g->vars.at[v].local != l)
            v++;

        /* The names go to the front.  */
        if (v < g->vars.n)
        {
            g->owned.at[i] = g->owned.at[kept];
            g->owned.at[kept++] = l;
        }
    }

    leaveowned (kept, pos_ (n));
    g->owned.n = kept;
}

val_t
with (node_t n, type_t want, uint32_t *isplace)
{
    const tree_t *x = N (n);
    uint32_t granted = g->granted;
    feats_t feats = g->env.feats;
    val_t v = { 0, ty_unit };

    checkattrs (x->a, x->b);

    each (a, x->a)
    {
        sym_t name = N (a)->a;

        if (name == name_unsafe)
        {
            uint32_t set = featset (a);

            needs (g->env.feats, set, N (a)->pos);
            g->granted |= set;
        }
        else if (name == name_likely)
            g->odds = 1;
        else if (name == name_unlikely)
            g->odds = 2;
        else if (name == name_unroll)
            g->unroll = attrnumber (a, 128);
        else if (name == name_vectorize)
        {
            g->vector = attrnumber (a, 128);
            g->vector = g->vector ? g->vector : 255;
        }
    }

    g->env.feats = scoped (feats, x->a);

    /* What is forbidden now is not granted by something around this.  */
    g->granted &= g->env.feats.on | ~f_unsafe;

    uint8_t kind = N (x->b)->kind;

    if (kind == n_let)
        let (x->b);
    else if (isplace
             && (kind == n_deref || kind == n_field || kind == n_index
                 || kind == n_name))
        *isplace = place (x->b);
    else
        v = expr (x->b, want);

    g->granted = granted;
    g->env.feats = feats;

    return v;
}

/* Return whether the statement N makes variables.  */
static bool
isletting (node_t n)
{
    while (N (n)->kind == n_with)
        n = N (n)->b;

    return N (n)->kind == n_let;
}

/* Warn if the statement N, whose value is a T, should not drop it.  */
static void
isused (node_t n, type_t t)
{
    uint8_t kind = N (n)->kind;
    decl_t d = T (baseof (t))->decl;

    if (isempty (t) || (kind != n_call && kind != n_method))
        return;

    if ((d && attrof (D (d)->attrs, name_must_use))
        || (g->called && attrof (D (g->called)->attrs, name_must_use)))
        warn (pos_ (n),
              "nobody uses this `%s`; use `let _ = ...` if this is "
              "right",
              typetext (t));
}

val_t
statement (node_t n)
{
    val_t v = { 0, ty_unit };

    if (N (n)->kind == n_let)
        let (n);
    else if (isletting (n))
        expr (n, 0);
    else
    {
        /* All values that it makes and nobody has end behind it.  */
        enter ();
        g->called = 0;
        v = expr (n, 0);
        isused (n, v.t);

        if (v.o && kindof (v.o) == v_move)
            keep (v, pos_ (n));

        quit (pos_ (n));
    }

    return v;
}

val_t
block (node_t n, type_t want)
{
    const tree_t *x = N (n);
    feats_t feats = g->env.feats;
    decl_t mod = g->env.mod, d = F (g->inst)->decl;
    bool isleft = false;
    node_t last = 0;
    type_t dropped = 0;

    checkattrs (x->c, 0);
    g->env.feats = scoped (feats, x->c);

    if (x->op)
        g->env.mod = blockof (n, mod, d ? D (d)->name : name_value,
                              g->env.feats, g->made);

    enter ();

    each (s, x->a)
    {
        if (N (s)->kind >= n_fn)
            continue;

        if (learning->isprobing)
            try_ (s, 0, NULL);
        else
        {
            last = s;
            dropped = statement (s).t;
            isleft |= dropped == ty_never;
        }
    }

    if (!x->b && !isleft && want && want == dropped && !isempty (want))
        fail (pos_ (last), "expected `%s`, but the `;` behind this drops it",
              typetext (want));

    val_t v = { 0, isleft ? ty_never : ty_unit };

    if (x->b)
    {
        if (!learning->isprobing)
            v = expr (x->b, want);
        else if (!try_ (x->b, want, &v))
        {
            learning->isdone = true;
            leave ();
        }

        if (want)
            v = coerce (v, want, pos_ (x->b));

        if (isleft)
            v = (val_t){ 0, ty_never };
    }

    v = quitwith (v, x->b ? pos_ (x->b) : x->d, x->d);
    g->env.feats = feats;
    g->env.mod = mod;

    return v;
}

void
meet (val_t v, uint32_t *l, type_t *t, uint32_t where, uint32_t pos)
{
    if (v.t == ty_never)
        return;

    if (!*t || *t == ty_never)
        *t = v.t;

    v = coerce (v, *t, pos);

    if (!*l && !isempty (*t))
        *l = addlocal (M, *t, 0, where);

    if (*l)
        storeto (placeof (*l), v, pos);
}

val_t
met (uint32_t l, type_t t, uint32_t pos)
{
    if (!l)
        return (val_t){ 0, t ? t : ty_never };

    push (&g->owned, l);

    return loadfrom (placeof (l), pos);
}

val_t
choose (node_t n, type_t want)
{
    const tree_t *x = N (n);
    uint32_t yes = addblock (M), no = addblock (M), end = addblock (M), l = 0;
    type_t t = x->c ? want : ty_unit;

    uint8_t odds = g->odds;
    uint32_t first = g->cur, last = M->blocks.n;

    g->odds = 0;
    enter ();
    cond (x->a, yes, no);

    /* All branches that decide this get the hint.  */
    for (uint32_t i = first; odds && i < M->blocks.n;
         i = i == first && first < last ? last : i + 1)
    {
        block_t *b = M->blocks.at + i;

        if (b->end == e_if && (b->to[0] == yes || b->to[1] == no))
            b->odds = odds;
    }

    g->cur = yes;
    meet (expr (x->b, t), &l, &t, pos_ (x->b), pos_ (x->b));
    jump (end);
    g->cur = no;

    if (x->c)
    {
        /* The names of the condition are only for what it let pass.  */
        uint32_t from = g->scopes.at[g->scopes.n - 1], n_ = g->vars.n - from;
        sym_t hidden[n_ + 1];

        for (uint32_t i = 0; i < n_; i++)
        {
            hidden[i] = g->vars.at[from + i].name;
            g->vars.at[from + i].name = 0;
        }

        meet (expr (x->c, t), &l, &t, pos_ (x->c), pos_ (x->c));

        for (uint32_t i = 0; i < n_; i++)
            g->vars.at[from + i].name = hidden[i];
    }

    jump (end);
    g->cur = end;
    quit (x->pos);

    return met (l, t, x->pos);
}

/* Go back to the first block of a loop, which is HEAD.  HINTS are for LLVM.  */
static void
repeat (uint32_t head, struct hints hints)
{
    jump (head);
    M->blocks.at[g->cur].hints = hints;
}

/* Begin a loop called LABEL at HEAD whose `continue` goes to NEXT, and return
   the hints for it.  */
static struct hints
openloop (sym_t label, uint32_t head, uint32_t next, uint32_t end)
{
    struct hints hints = { g->unroll, g->vector };

    g->unroll = g->vector = 0;
    jump (head);
    push (&g->loops,
          (struct loop){
              .next = next, .end = end, .depth = g->scopes.n, .label = label });
    g->cur = head;

    return hints;
}

val_t
whileloop (node_t n)
{
    const tree_t *x = N (n);
    uint32_t head = addblock (M), body = addblock (M), no = addblock (M);
    uint32_t end = addblock (M);
    struct hints hints = openloop (x->c, head, head, end);

    enter ();
    cond (x->a, body, no);
    g->cur = body;
    exprto (x->b, ty_unit);
    leavescopes (g->scopes.n - 2, x->pos);
    repeat (head, hints);
    g->cur = no;
    quit (x->pos);
    jump (end);
    g->cur = end;
    g->loops.n--;

    return (val_t){ 0, ty_unit };
}

/* Leave the loop number I with V.  */
static void
leaveloop (uint32_t i, val_t v, uint32_t pos)
{
    struct loop *l = g->loops.at + i;

    if (v.t == ty_never)
        return;

    if (!l->want)
        l->want = v.t;

    v = coerce (v, l->want, pos);

    if (!l->result && !isempty (v.t))
        l->result = addlocal (M, v.t, 0, pos);

    if (l->result)
        storeto (placeof (l->result), v, pos);

    l->isleft = true;
    leavescopes (l->depth, pos);
    jump (l->end);
    g->cur = addblock (M);
}

val_t
leave_ (node_t n)
{
    const tree_t *x = N (n);
    bool isbreak = x->kind == n_break;
    sym_t label = isbreak ? x->b : x->a;
    uint32_t i = g->loops.n;

    /* Without a label, it is for the first loop around it.  */
    while (i
           && (label ? g->loops.at[i - 1].label != label
                     : g->loops.at[i - 1].isblock))
        i--;

    if (!i && label)
        fail (x->pos, "nothing around this has the label `'%s`",
              textof (label));

    if (!i--)
        fail (x->pos, "this is not in a loop");

    struct loop l = g->loops.at[i];
    val_t done = { 0, ty_never };

    if (!isbreak)
    {
        if (l.isblock)
            fail (x->pos, "only a loop can go on");

        leavescopes (l.depth, x->pos);
        jump (l.next);
        g->cur = addblock (M);

        return done;
    }

    if (x->a && !l.isloop)
        fail (x->pos, "only `loop` has a value");

    if (!x->a && l.result)
        fail (x->pos, "this `break` needs a value, as another one has");

    leaveloop (i, x->a ? expr (x->a, l.want) : (val_t){ 0, ty_unit }, x->pos);

    return done;
}

val_t
endless (node_t n, type_t want)
{
    const tree_t *x = N (n);
    uint32_t head = addblock (M), end = addblock (M);
    struct hints hints = openloop (x->b, head, head, end);
    struct loop *own = g->loops.at + g->loops.n - 1;

    own->isloop = true;
    own->isblock = x->op;
    own->want = want;

    if (x->op)
    {
        /* The end of the block gives its value, too.  */
        val_t v = expr (x->a, want);

        leaveloop (g->loops.n - 1, v, pos_ (x->a));
        M->blocks.at[g->cur].end = e_stop;
    }
    else
    {
        exprto (x->a, ty_unit);
        repeat (head, hints);
    }

    g->cur = end;

    struct loop l = g->loops.at[--g->loops.n];

    return met (l.result, l.isleft ? l.want : 0, x->pos);
}

/* Run the body of the loop N for the number in the local AT from LOW to before
   HIGH, or to HIGH if ISUPTO.  If LIST is not 0, the name is its element.  */
static void
count (node_t n, val_t low, val_t high, bool isupto, uint32_t list, bool ismut)
{
    const tree_t *x = N (n), *name = N (x->a);
    uint32_t pos = x->pos, head = addblock (M), body = addblock (M);
    uint32_t next = addblock (M), end = addblock (M);
    type_t t = low.t;

    /* The counter gets a local of its own, so the body cannot change it.  */
    uint32_t at = temp (t, pos);

    storeto (placeof (at), low, pos);
    high = hold (high, pos);
    M->locals.at[at].ismut = true;

    struct hints hints = openloop (x->d, head, next, end);

    branch (operate (isupto ? o_le : o_lt, copyof (at), high, ty_bool, pos),
            body, end);
    g->cur = body;
    enter ();

    val_t now = copyof (at);

    if (list)
    {
        /* The length is that of the loop, so there is nothing to check.  */
        uint32_t i = temp (t, pos), p = deref (placeof (list));

        storeto (placeof (i), now, pos);
        p = stepto (p, p_index, i, T (placetype (p))->of);
        now = refto (p, ismut, pos);
    }

    if (name->kind == n_bind)
    {
        uint32_t l = temp (now.t, name->pos);

        storeto (placeof (l), now, pos);
        M->locals.at[l].name = name->a;
        M->locals.at[l].ismut = name->op;
        M->locals.at[l].isread = true;
        bindname (name->a, name->mark, l);
    }
    else if (iscertain (x->a, now.t))
        bindall (x->a, inplace (now, pos), false);
    else
        fail (name->pos, "this pattern does not cover all values");

    exprto (x->c, ty_unit);
    quit (pos);
    jump (next);
    g->cur = next;

    if (isupto)
    {
        /* The last number may be the largest of its type.  */
        uint32_t more = addblock (M);

        branch (operate (o_lt, copyof (at), high, ty_bool, pos), more, end);
        g->cur = more;
    }

    /* This cannot overflow, as it is below HIGH.  */
    now = operate (o_add, copyof (at), number (t, 1), t, pos);
    storeto (placeof (at), now, pos);
    repeat (head, hints);
    g->cur = end;
    g->loops.n--;
}

node_t
tryof (type_t t)
{
    t = baseof (t);

    if (T (t)->kind != t_enum)
        return 0;

    node_t a = attrof (D (T (t)->decl)->attrs, name_try);

    if (a && countof (layout (t)->fields) != 2)
        fail (N (a)->pos, "an enum with `#[try]` has two variants");

    return a;
}

/* Run a loop over what the function `next` of an object returns.  */
static void
iterate (node_t n, uint32_t object, decl_t d)
{
    const tree_t *x = N (n);
    uint32_t pos = x->pos, head = addblock (M), body = addblock (M);
    uint32_t no = addblock (M), end = addblock (M);
    struct hints hints = openloop (x->d, head, head, end);

    enter ();

    val_t v = d ? call (d, placetype (object), 0, again (object), 0, 0, pos)
                : callnext (again (object), pos);

    if (!tryof (v.t)
        || countof (T (itemof (layout (v.t)->fields, 0))->args) != 1)
        fail (pos, "`next` returns an enum with `#[try]`, whose first variant "
                   "has one value");

    uint32_t l = keep (v, pos);
    val_t tag = readtagof (placeof (l), v.t, pos);
    type_t parts = itemof (T (v.t)->fields, 0),
           of = itemof (T (parts)->args, 0);

    branch (isvariant (tag, v.t, 0, pos), body, no);
    g->cur = body;
    enter ();

    if (!iscertain (x->a, of))
        fail (pos_ (x->a), "this pattern does not cover all values");

    bool ismoved = ismoving (x->a, of);

    uint32_t p = ismoved ? apart (placeof (l), pos) : placeof (l);

    bindall (x->a, stepto (stepto (p, p_variant, 0, parts), p_field, 0, of),
             ismoved);
    exprto (x->c, ty_unit);
    quit (pos);
    leavescopes (g->scopes.n - 2, pos);
    repeat (head, hints);
    g->cur = no;
    quit (pos);
    jump (end);
    g->cur = end;
    g->loops.n--;
}

void
bounds (node_t n, type_t of, val_t v[2])
{
    const tree_t *x = N (n);

    /* In `0..n`, the end tells the type.  */
    if (!of && isopen (x->a) && !isopen (x->b))
    {
        v[1] = expr (x->b, 0);
        v[0] = expr (x->a, baseof (v[1].t));
    }
    else
    {
        v[0] = hold (expr (x->a, of), x->pos);
        v[1] = expr (x->b, of ? of : baseof (v[0].t));
    }

    v[0] = coerce (v[0], of ? of : baseof (v[0].t), x->pos);
    v[1] = coerce (v[1], v[0].t, pos_ (x->b));

    if (T (v[0].t)->kind != t_int)
        fail (x->pos, "a range has integers");
}

val_t
forloop (node_t n)
{
    const tree_t *x = N (n), *y = N (x->b);
    uint32_t pos = x->pos;
    val_t done = { 0, ty_unit };

    enter ();

    if (y->kind == n_range)
    {
        val_t v[2];

        bounds (x->b, 0, v);
        count (n, v[0], v[1], y->op, 0, false);
        quit (pos);

        return done;
    }

    uint32_t p = place (x->b);
    type_t t = baseof (placetype (p));

    uint8_t kind = T (t)->kind == t_ref ? T (T (t)->of)->kind : 0;

    /* A type can stand for the slice in it.  */
    while (kind && kind != t_slice && kind != t_array && !methodfor (t, r_next)
           && methodfor (baseof (T (t)->of), r_deref))
    {
        bool ismut = T (t)->ismut;

        p = inplace (borrow (through (deref (p), pos), ismut, pos), pos);
        t = baseof (placetype (p));
        kind = T (t)->kind == t_ref ? T (T (t)->of)->kind : 0;
    }

    if (kind == t_slice || kind == t_array)
    {
        bool ismut = T (t)->ismut;
        val_t all
            = coerce (loadfrom (p, pos),
                      typeref (typeslice (T (T (t)->of)->of), ismut), pos);
        uint32_t l = temp (all.t, pos);

        storeto (placeof (l), all, pos);

        val_t len = lengthof (deref (placeof (l)), pos);

        count (n, number (ty_usize, 0), len, false, l, ismut);
        quit (pos);

        return done;
    }

    bool isborrowed = T (t)->kind == t_ref && T (t)->ismut;

    t = isborrowed ? T (t)->of : t;

    decl_t d = T (t)->kind == t_gen ? 0 : methodfor (t, r_next);

    if (!d && T (t)->kind != t_gen)
        fail (pos_ (x->b), "`%s` cannot be the values of a loop%s",
              typetext (baseof (placetype (p))),
              kind || T (t)->kind != t_array ? "" : "; borrow it");

    uint32_t l = keep (loadfrom (p, pos), pos);

    if (M->locals.at[l].name)
        fail (pos, "this cannot be the values of a loop");

    M->locals.at[l].ismut = true;
    iterate (n, isborrowed ? deref (placeof (l)) : placeof (l), d);
    quit (pos);

    return done;
}

/* End the block with a `yield`.  */
static void
pause (bool isfirst, uint32_t pos)
{
    uint32_t next = addblock (M), drop = addblock (M);
    block_t *b = M->blocks.at + g->cur;

    b->end = e_yield;
    b->isfirst = isfirst;
    b->to[0] = next;
    b->to[1] = drop;
    g->cur = drop;
    leavescopes (0, pos);
    M->blocks.at[g->cur].end = e_return;
    g->cur = next;
}

void
firstyield (uint32_t pos)
{
    type_t of = gens.at[F (g->inst)->maker].of;

    if (borrowing (of))
        M->given = addlocal (M, typetuple (listof (&of, 1)), 0, pos);

    pause (true, pos);
}

val_t
yield (node_t n)
{
    const tree_t *x = N (n);
    const instinfo_t *f = F (g->inst);

    if (!g->inst || !f->maker || f->part != g_body || g->mode)
        fail (x->pos, "only a function that returns `impl Iter<T>` can yield");

    if (x->op)
    {
        /* All values of another one.  */
        sym_t name = name_given;
        node_t v = addnode (n_name, 0, x->pos, name, 0, 0, 0);

        v = addnode (n_yield, 0, x->pos, v, 0, 0, 0);
        v = addnode (n_block, 0, x->pos, 0, v, 0, x->pos);

        node_t p = addnode (n_bind, 0, x->pos, name, 0, 0, 0);

        return forloop (addnode (n_for, 0, x->pos, p, x->a, v, 0));
    }

    type_t of = gens.at[f->maker].of;
    val_t v = { 0, ty_unit };

    if (x->a)
        v = exprto (x->a, of);
    else if (of != ty_unit)
        fail (x->pos, "a `%s` is expected behind `yield`", typetext (of));

    if (v.t == ty_never)
        return v;

    if (M->given && v.o && kindof (v.o) != v_const)
    {
        /* Whoever gets it may keep it, so its loans last until the end.  */
        uint32_t l = keep (v, x->pos);
        uint32_t to = stepto (placeof (M->given), p_field, 0, of);

        storeto (to, (val_t){ opnd (v_copy, placeof (l)), of }, x->pos);
        v = loadfrom (placeof (l), x->pos);
    }

    storeto (placeof (0), make (M->locals.at[0].type, 0, &v, 1, x->pos),
             x->pos);
    pause (false, x->pos);

    return (val_t){ 0, ty_unit };
}

void
leavewith (val_t v, uint32_t pos)
{
    type_t t = M->locals.at[0].type;

    /* The end of a generator.  */
    if (F (g->inst)->maker)
    {
        if (v.t == ty_never)
            return;

        if (v.t != t)
        {
            coerce (v, ty_unit, pos);
            v = make (t, 1, NULL, 0, pos);
        }
    }

    /* The first result of a closure tells the type of all.  */
    if (!t && v.t != ty_never)
        t = M->locals.at[0].type = fixed (v.t);

    v = coerce (v, t, pos);

    decl_t d = F (g->inst)->decl;

    if (d && attrof (D (d)->attrs, name_post) && !isempty (t))
    {
        struct outside o = inside (g->env, 1, y_post, pos);

        bindparams (N (D (d)->node)->c, NULL);

        uint32_t l = keep (v, pos);

        bindname (name_result, 0, l);
        requireall (D (d)->attrs, name_post);
        back (o);
        v = loadfrom (placeof (l), pos);
    }

    if (!isempty (t))
        storeto (placeof (0), v, pos);

    leavescopes (0, pos);
    stop (e_return);
}

/* Return V, a part of an error, as a T: as it is, or as the trait for this
   makes one of it.  */
static val_t
aserror (val_t v, type_t t, uint32_t pos)
{
    decl_t trait = roleof (r_from);
    list_t args = listof (&v.t, 1);

    if (v.t == t || !trait || !implements (t, trait, args))
        return coerce (v, t, pos);

    decl_t d = methodin (t, trait, args, rolename (r_from));

    return callinst (instof (d, t, implargs (d, t)), &v, 1, pos);
}

val_t
attempt (node_t n)
{
    const tree_t *x = N (n);
    val_t v = expr (x->a, 0);
    type_t t = v.t, to = M->locals.at[0].type;
    uint32_t pos = x->pos;

    if (!tryof (t))
        fail (pos, "`?` needs an enum with `#[try]`, and not `%s`",
              typetext (t));

    if (T (to)->decl != T (t)->decl)
        fail (pos, "`?` leaves with a `%s`, but the function returns `%s`",
              typetext (t), typetext (to));

    uint32_t l = keep (v, pos), good = addblock (M), bad = addblock (M);
    val_t tag = readtagof (placeof (l), t, pos);

    branch (isvariant (tag, t, 0, pos), good, bad);

    /* Both ways take the value apart, so a new local has it.  */
    bool iscopy = layout (t)->iscopy;
    uint32_t whole = l;

    for (int i = 1; i >= 0; i--)
    {
        type_t parts = itemof (T (t)->fields, i);
        uint32_t count = countof (T (parts)->args);
        val_t values[count + 1];

        g->cur = i ? bad : good;

        if (!iscopy)
        {
            whole = addlocal (M, t, 0, pos);
            M->locals.at[whole].isapart = true;
            storeto (placeof (whole), (val_t){ opnd (v_move, placeof (l)), t },
                     pos);
        }

        for (uint32_t k = 0; k < count; k++)
        {
            type_t of = itemof (T (parts)->args, k);
            uint32_t p = stepto (placeof (whole), p_variant, i, parts);

            values[k] = taken (stepto (p, p_field, k, of));
        }

        if (i)
        {
            const list_t want = T (itemof (layout (to)->fields, 1))->args;

            for (uint32_t k = 0; k < count; k++)
                values[k] = aserror (values[k], itemof (want, k), pos);

            leavewith (make (to, 1, values, count, pos), pos);
        }
        else if (count > 1)
            fail (pos, "the first variant has more than one value");
        else
            return count ? hold (values[0], pos) : (val_t){ 0, ty_unit };
    }

    return v;
}

/* Return the place that the assignment N is for.  If a function `index` or
   `deref` is called on the way to it, its one that can change borrows all of
   its object.  So the new value has to come first: then this forgets the place,
   sets VALUE to a name for the value, and makes the place again.  */
static uint32_t
placefor (const tree_t *x, node_t *value)
{
    uint32_t block = g->cur, stmts = M->blocks.at[block].stmts.n;
    uint32_t owned = g->owned.n, vars = g->vars.n, before = g->indexed.n;
    uint32_t blocks = M->blocks.n, to = place (x->a);

    if (g->indexed.n == before)
        return to;

    type_t t = placetype (to);

    M->blocks.at[block].stmts.n = stmts;
    M->blocks.at[block].end = 0;
    M->blocks.n = blocks;
    g->cur = block;
    g->owned.n = owned;
    g->vars.n = vars;
    g->indexed.n = before;

    bool isnumber = T (baseof (t))->kind <= t_float;
    val_t v = x->op ? expr (x->b, isnumber ? baseof (t) : 0) : exprto (x->b, t);
    sym_t name = symof ("new value");

    bindname (name, 0, keep (v, x->pos));
    *value = addnode (n_name, 0, pos_ (x->b), name, 0, 0, 0);
    to = place (x->a);
    needsmut (to, x->pos);

    return to;
}

val_t
set (node_t n)
{
    static const val_t done = { 0, ty_unit };
    const tree_t *x = N (n);
    uint32_t pos = x->pos;
    uint8_t kind = N (x->a)->kind;
    node_t value = x->b;

    if (kind != n_name && kind != n_field && kind != n_index && kind != n_deref
        && kind != n_with && kind != n_macro)
        fail (pos, "there is no place here that a value can go to");

    if (!x->op && iswild (x->a))
    {
        val_t v = expr (value, 0);

        if (v.o && kindof (v.o) == v_move)
            keep (v, pos);

        return done;
    }

    uint32_t to = placefor (x, &value);
    type_t t = placetype (to);
    val_t v;

    if (x->op)
    {
        op_t op = (op_t)(x->op - 1);
        decl_t d = op > o_shr ? 0 : methodfor (t, r_assign + op);

        if (d)
        {
            needsmut (to, pos);
            call (d, t, 0, to, listof (&value, 1), 0, pos);

            return done;
        }

        v = overloaded (op, again (to), value, 0, pos);

        /* The function took the old value if it cannot be copied.  */
        if (v.t)
        {
            v = coerce (v, t, pos);
            needsmut (to, pos);
            storeto (again (to), v, pos);
            guard (to, false, pos);

            return done;
        }

        v = loadfrom (again (to), pos);

        if (!isquiet (value))
            v = hold (v, pos);

        v = coerce (binary (op, v, expr (value, rightof (op, value, v.t)), pos),
                    t, pos);
    }
    else
    {
        v = exprto (value, t);

        /* The first value tells the type of a name without one.  */
        if (!t && v.t != ty_never)
        {
            M->locals.at[M->places.at[to].local].type = v.t;
            M->places.at[to].type = v.t;
        }

        if (!isquiet (x->a))
            v = hold (v, pos);
    }

    /* The first value of a name that is not `mut` is checked in own.c.  */
    if (M->places.at[to].n || !M->locals.at[M->places.at[to].local].islate)
        needsmut (to, pos);

    if (placetype (to) && layout (placetype (to))->isdrop)
        add ((stmt_t){ .kind = s_drop, .op = 1, .place = again (to) }, pos);

    storeto (again (to), v, pos);
    guard (to, false, pos);

    return done;
}
