/* body.c - Whole functions.

   Part of the LEM project, under the MIT License.
   SPDX-License-Identifier: MIT.  */

#include "gen/gen.h"

/* Functions.  */

/* Begin the function I, whose result is a T.  */
struct gen *
begin (inst_t i, env_t e, type_t t)
{
    struct gen *new = lend (sizeof *new);

    if (!new)
        die ("there is no memory");

    new->before = g;
    new->inst = i;
    new->env = e;
    new->m = F (i)->mir = take (sizeof (mir_t));
    g = new;
    push (&M->places, (place_t){ 0 });
    push (&M->constants, (constant_t){ 0 });
    push (&M->lists, 0);
    push (&M->blocks, (block_t){ 0 });
    addlocal (M, t, 0, 0);
    g->cur = addblock (M);
    enter ();

    return g;
}

/* Give all numbers without a type an end, now that all their uses are known. */
void
closetypes (void)
{
    if (learning->isprobing)
        return;

    for (uint32_t i = 0; i < M->locals.n; i++)
        M->locals.at[i].type
            = M->locals.at[i].type ? fixed (M->locals.at[i].type) : ty_unit;

    for (uint32_t i = 1; i < M->places.n; i++)
    {
        place_t *p = M->places.at + i;

        p->type = p->n ? fixed (p->type) : M->locals.at[p->local].type;
    }

    for (uint32_t i = 1; i < M->constants.n; i++)
    {
        constant_t *c = M->constants.at + i;

        if (!T (c->type)->isopen)
            continue;

        c->type = fixed (c->type);

        if (wrap (c->type, c->bits) != c->bits)
            fail (c->a, "this number is not a `%s`", typetext (c->type));
    }
}

/* Forget the function in work.  */
void
finish (void)
{
    struct gen *old = g;

    g = old->before;
    vecdrop (&old->vars);
    vecdrop (&old->loops);
    vecdrop (&old->watched);
    vecdrop (&old->owned);
    vecdrop (&old->scopes);
    vecdrop (&old->indexed);
    giveback (old, sizeof *old);
}

struct count
countfrom (uint64_t from, uint64_t to, uint32_t pos)
{
    struct count c = { temp (ty_usize, pos), addblock (M), addblock (M) };
    uint32_t body = addblock (M);
    val_t now = { opnd (v_copy, placeof (c.at)), ty_usize };

    storeto (placeof (c.at), number (ty_usize, from), pos);
    jump (c.head);
    g->cur = c.head;
    branch (operate (o_lt, now, number (ty_usize, to), ty_bool, pos), body,
            c.end);
    g->cur = body;

    return c;
}

void
countnext (struct count c, uint32_t pos)
{
    val_t now = { opnd (v_copy, placeof (c.at)), ty_usize };

    storeto (placeof (c.at),
             operate (o_add, now, number (ty_usize, 1), ty_usize, pos), pos);
    jump (c.head);
    g->cur = c.end;
}

void
dropsome (uint32_t place, uint64_t from, uint64_t to, uint32_t pos)
{
    struct count c = countfrom (from, to, pos);

    put (s_drop, pos)->place
        = stepto (place, p_index, c.at, T (baseof (placetype (place)))->of);
    countnext (c, pos);
}

/* Make the function that drops what its parameter points to.  */
static void
makeglue (inst_t i)
{
    type_t t = F (i)->glue;
    env_t e = { .feats = { f_all, 0, u_allow }, .mod = 1 };

    begin (i, e, ty_unit);
    g->granted = f_unsafe;

    uint32_t p = addlocal (M, typeptr (t, true), 0, 0);
    const typeinfo_t *x = layout (t);

    M->locals.at[p].isparam = true;

#define target() deref (placeof (p))

    if (x->isown)
    {
        val_t v = refto (target (), true, 0);

        callinst (instof (dropof (t), t, x->args), &v, 1, 0);
    }

    if (x->kind == t_struct || x->kind == t_tuple || x->kind == t_closure)
        each (f, x->fields)
            if (layout (f)->isdrop)
                put (s_drop, 0)->place = stepto (target (), p_field, i_f, f);

    if (x->kind == t_enum)
    {
        val_t tag = readtagof (target (), t, 0);

        each (v, x->fields)
        {
            if (!layout (v)->isdrop)
                continue;

            uint32_t yes = addblock (M), no = addblock (M);
            branch (isvariant (tag, t, i_v, 0), yes, no);
            g->cur = yes;

            each (f, T (v)->args)
                if (layout (f)->isdrop)
                {
                    uint32_t at = stepto (stepto (target (), p_variant, i_v, v),
                                          p_field, i_f, f);

                    put (s_drop, 0)->place = at;
                }

            jump (no);
            g->cur = no;
        }
    }

    if (x->kind == t_array && x->value)
        dropsome (target (), 0, x->value, 0);

#undef target

    M->blocks.at[g->cur].end = e_return;
    finish ();
}

/* Add the parameters of the declared function to it.  */
static void
addparams (void)
{
    const instinfo_t *f = F (g->inst);

    each (p, N (D (f->decl)->node)->c)
    {
        uint32_t l = addlocal (M, itemof (f->params, i_p), N (p)->a, pos_ (p));

        M->locals.at[l].isparam = true;
    }
}

/* Make the function I, which puts its parameters into a new generator.  */
static void
start (inst_t i)
{
    instinfo_t *f = F (i);
    decl_t d = f->decl;
    const tree_t *x = N (D (d)->node);

    /* The body has the same numbers for the parameters.  */
    begin (i, envof (d, f->self, f->args), f->result);
    addparams ();

    list_t types_ = layout (f->result)->fields;
    const uint32_t *fields = gens.at[f->maker].fields;

    storeto (stepto (placeof (0), p_field, 0, itemof (types_, 0)),
             number (itemof (types_, 0), 0), x->pos);

    each (p, x->c)
        if (fields[i_p + 1])
        {
            uint32_t k = fields[i_p + 1];

            storeto (stepto (placeof (0), p_field, k, itemof (types_, k)),
                     loadfrom (placeof (i_p + 1), pos_ (p)), pos_ (p));
        }

    stop (e_return);
}

/* Make the function I, which only checks what its function asks for.  */
static void
forward (inst_t i)
{
    instinfo_t *f = F (i);
    uint32_t n = countof (f->params);
    val_t v[n + 1];

    begin (i, f->env, f->result);
    g->granted = f_unsafe;

    each (p, f->params)
        M->locals.at[addlocal (M, p, 0, 0)].isparam = true;

    for (uint32_t k = 0; k < n; k++)
    {
        M->locals.at[k + 1].name = symof (print ("%u", k));
        v[k] = loadfrom (placeof (k + 1), 0);
    }

    leavewith (callinst (f->calls, v, n, 0), 0);
}

inst_t
triedmain (inst_t i)
{
    type_t t = baseof (F (i)->result);

    if (!tryof (t))
        return 0;

    decl_t d = F (i)->decl;
    uint32_t pos = posof (d);
    node_t good = itemof (N (D (T (t)->decl)->node)->c, 0);

    if (itemof (T (itemof (layout (t)->fields, 0))->args, 0) != ty_unit)
        fail (pos, "`main` returns nothing when all is well, as with "
                   "`Result<(), E>`");

    /* match main () { Ok(_) => 0, _ => 1 } */
    node_t any = addnode (n_any, 0, pos, 0, 0, 0, 0);
    node_t name = addnode (n_name, 0, pos, D (d)->name, 0, 0, 0);
    node_t first = addnode (n_name, 0, pos, N (good)->a, 0, 0, 0);
    node_t arms[2];

    for (int k = 0; k < 2; k++)
    {
        ints.at[ints.n] = k;

        node_t value = addnode (n_int, 0, pos, ints.n++, 0, 0, 0);
        node_t x
            = k ? any : addnode (n_part, 0, pos, first, listof (&any, 1), 0, 0);

        arms[k] = addnode (n_arm, 0, pos, x, 0, value, 0);
    }

    node_t run = addnode (n_call, 0, pos, name, 0, 0, 0);
    inst_t all = insts.n++;

    *F (all) = (instinfo_t){
        .decl = d,
        .form = i_expr,
        .expr = addnode (n_match, 0, pos, run, listof (arms, 2), 0, 0),
        .env = { .mod = D (d)->mod, .feats = D (d)->feats },
        .result = ty_i32,
        .name = "start",
    };

    return all;
}

/* Make the value of I, which has no declaration.  */
static void
whole (inst_t i)
{
    instinfo_t *f = F (i);

    begin (i, f->env, f->result);
    leavewith (expr (f->expr, f->result), pos_ (f->expr));
}

/* Report if T does not fit the bound B, which belongs to E.  */
static void
needsfit (type_t t, node_t b, const env_t *e, uint32_t pos)
{
    const char *why = misfit (t, b, e);

    if (why)
        fail (pos, "%s", why);
}

/* Set the result of I, which only has bounds, to what its body returns.  */
static void
checksome (inst_t i, const env_t *e)
{
    decl_t d = F (i)->decl, trait = D (d)->trait;
    node_t n = itemof (N (D (d)->node)->d, 0), other = intrait (d);
    type_t t = M->locals.at[0].type ? fixed (M->locals.at[0].type) : ty_never;

    each (b, N (n)->a)
        needsfit (t, b, e, pos_ (n));

    if (other)
    {
        env_t in = { .mod = D (trait)->mod,
                     .self = e->self,
                     .names = D (trait)->generics,
                     .args = traitargs (d, e->self),
                     .feats = D (d)->feats,
                     .of = D (d)->of };

        other = itemof (N (other)->d, 0);

        each (b, other ? N (other)->a : 0)
            needsfit (t, b, &in, pos_ (n));
    }

    M->locals.at[0].type = F (i)->result = t;
}

/* Make the function I from the body in its declaration.  */
static void
declared (inst_t i)
{
    instinfo_t *f = F (i);
    decl_t d = f->decl;
    const tree_t *x = N (D (d)->node);
    env_t e = envof (d, f->self, f->args);
    node_t body = itemof (x->d, 1);

    readlate (body);
    begin (i, e, f->result);
    addparams ();

    each (p, x->c)
    {
        M->locals.at[i_p + 1].ismut = N (p)->op;
        push (&g->owned, i_p + 1);
        bindname (N (p)->a, N (p)->mark, i_p + 1);
    }

    /* What callers have made sure of.  */
    if (attrof (D (d)->attrs, name_pre))
    {
        struct outside o = inside (e, 2, y_pre, x->pos);

        bindparams (d, NULL);
        requireall (D (d)->attrs, name_pre);
        back (o);
    }

    each (p, x->c)
    {
        type_t t = itemof (f->params, i_p);
        uint32_t at = placeof (i_p + 1);

        if (T (t)->kind == t_ref)
        {
            at = deref (at);
            t = T (t)->of;
        }

        if (hasinv (t))
            invariant (at, 2, 0);
    }

    if (f->maker)
    {
        firstyield (x->pos);
        exprto (body, ty_unit);
        leavewith ((val_t){ 0, ty_unit }, x->pos);
    }
    else
        leavewith (expr (body, f->result),
                   pos_ (N (body)->b ? N (body)->b : body));

    /* `impl Trait` is what the body returns.  */
    if (!f->result && !learning->isprobing)
        checksome (i, &e);
}

void
bodyof (inst_t i)
{
    instinfo_t *f = F (i);

    if (f->form == i_glue && T (f->glue)->kind == t_gen)
        makestep (i, T (f->glue)->value, true);
    else if (f->form == i_glue)
        makeglue (i);
    else if (f->maker && f->part == g_next)
        makestep (i, f->maker, false);
    else
    {
        if (f->form == i_calls)
            forward (i);
        else if (f->form == i_object)
            callthrough (i);
        else if (f->maker && f->part == g_make)
            start (i);
        else if (f->form == i_expr)
            whole (i);
        else
            declared (i);

        closetypes ();
        finish ();
    }
}
