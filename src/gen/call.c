/* call.c - Calls, and what makes structs.

   Part of the LEM project, under the MIT License.
   SPDX-License-Identifier: MIT.  */

#include "gen/gen.h"
#include <string.h>

/* Calls.  */

/* Set the names in <> of D that the type T tells, which fits the bounds BOUNDS:
   `G: gen<T>` tells what T is.  */
static void
inferbounds (list_t bounds, type_t t, decl_t d, uint32_t *args)
{
    each (b, bounds)
    {
        const tree_t *x = N (b);

        if (isgenbound (b))
            infer (itemof (x->b, 0), givenby (t), d, args);
        else if (x->kind == n_name)
            each (a, x->b)
            {
                /* `Iter<Item = T>` tells it, too.  */
                decl_t own = N (a)->kind == n_init ? memberin (t, N (a)->a) : 0;

                if (own && D (own)->kind == n_type)
                    infer (N (a)->b, membertype (own, t), d, args);
            }
    }
}

/* Set the names in <> of D that the type T for the tree N tells.  ARGS has
   those that are known.  */
void
infer (node_t n, type_t t, decl_t d, uint32_t *args)
{
    const tree_t *x = N (n);
    const typeinfo_t *y = T (t);

    if (!t || t == ty_never || y->kind == t_later)
        return;

    switch (x->kind)
    {
    case n_name:
    {
        if (x->c)
            break;

        /* Self has the names of the impl.  */
        if (!strcmp (textof (x->a), "Self") && D (d)->impl)
        {
            list_t own = implargs (D (d)->of, t);

            for (uint32_t i = 0; i < D (d)->nhead && i < countof (own); i++)
                args[i] = args[i] ? args[i] : fixed (itemof (own, i));

            break;
        }

        int own = nameat (D (d)->generics, x->a);

        if (own >= 0)
        {
            if (!args[own])
            {
                args[own] = fixed (t);
                inferbounds (N (itemof (D (d)->generics, own))->b, args[own], d,
                             args);
            }

            return;
        }

        if (countof (x->b) && countof (x->b) == countof (y->args))
            each (a, x->b)
                infer (a, itemof (y->args, i_a), d, args);
        else if (countof (x->b) == 1
                 && (y->kind == t_range || y->kind == t_atomic))
            infer (itemof (x->b, 0), y->of, d, args);

        break;
    }

    case n_ref:
    case n_ptr:
        if (y->kind == (x->kind == n_ref ? t_ref : t_ptr))
            infer (x->a, y->of, d, args);
        break;

    case n_slice:
        if (y->kind == t_slice || y->kind == t_array)
            infer (x->a, y->of, d, args);
        break;

    case n_repeat:
        if (y->kind == t_array)
        {
            infer (x->a, y->of, d, args);

            if (N (x->b)->kind == n_name)
                infer (x->b, typevalue (y->value, ty_usize), d, args);
        }
        break;

    case n_sign:
    {
        list_t sign = signof (t);

        if (countof (sign) == countof (x->a))
            each (a, x->a)
                infer (a, itemof (sign, i_a), d, args);
        break;
    }

    case n_tuple:
        if (y->kind == t_tuple && countof (y->args) == countof (x->a))
            each (a, x->a)
                infer (a, itemof (y->args, i_a), d, args);
        break;
    }
}

/* Return whether the tree N has a name in <> of D that ARGS does not know.  */
static bool
isunknown (node_t n, decl_t d, const uint32_t *args)
{
    const tree_t *x = N (n);

    if (!n)
        return false;

    switch (x->kind)
    {
    case n_name:
    {
        if (x->c)
            return isunknown (x->c, d, args);

        int own = nameat (D (d)->generics, x->a);

        if (own >= 0)
            return !args[own];

        if (D (d)->impl && !strcmp (textof (x->a), "Self"))
            for (uint32_t i = 0; i < D (d)->nhead; i++)
                if (!args[i])
                    return true;

        each (a, x->b)
            if (isunknown (a, d, args))
                return true;

        return false;
    }

    case n_repeat:
        return isunknown (x->a, d, args) || isunknown (x->b, d, args);

    case n_ref:
    case n_ptr:
    case n_slice:
        return isunknown (x->a, d, args);

    case n_tuple:
    case n_sign:
        each (a, x->a)
            if (isunknown (a, d, args))
                return true;
    }

    return false;
}

/* Return the type of the tree N, or 0 if F does not know enough.  */
static type_t
typeof_ (node_t n, struct fit *f)
{
    if (isunknown (n, f->d, f->args))
        return 0;

    env_t e
        = envof (f->d, f->self, listof (f->args, countof (D (f->d)->generics)));

    return resolve (n, &e);
}

/* Set the arguments in <> that the program wrote.  */
static void
explicit (struct fit *f, list_t from, uint32_t first, uint32_t pos)
{
    uint32_t count = countof (D (f->d)->generics);

    if (!countof (from))
        return;

    if (countof (from) != count - first)
        fail (pos, "there are %u parameters in <>, and not %u", count - first,
              countof (from));

    each (a, from)
    {
        node_t p = itemof (D (f->d)->generics, first + i_a);

        /* The arguments have to tell this one.  */
        if (iswild (a))
            continue;

        if (N (p)->c)
        {
            env_t e = envof (f->d, f->self, 0);
            type_t of = resolve (N (p)->c, &e);

            if (N (a)->kind == n_name)
            {
                type_t t = resolve (a, &g->env);

                if (T (t)->kind == t_value)
                {
                    f->args[first + i_a] = t;
                    continue;
                }
            }

            f->args[first + i_a] = typevalue (numberof (a, of, &g->env), of);
        }
        else
            f->args[first + i_a] = resolve (a, &g->env);
    }
}

/* Set the arguments of the trait whose body F has, once its type is known.  */
static void
fittrait (struct fit *f)
{
    const declinfo_t *i = D (f->d);

    if (i->nimpl == i->nhead || f->args[i->nhead])
        return;

    for (uint32_t k = 0; k < i->nhead; k++)
        if (!f->args[k])
            return;

    type_t t
        = f->self ? f->self : envof (i->of, 0, listof (f->args, i->nhead)).self;

    each (a, traitargs (f->d, t))
        f->args[i->nhead + i_a] = a;
}

/* Return the list of the arguments in <>, or fail if one is unknown.  */
list_t
allknown (struct fit *f, uint32_t pos)
{
    uint32_t count = countof (D (f->d)->generics);

    fittrait (f);

    for (uint32_t i = 0; i < count; i++)
        if (!f->args[i])
            fail (pos, "nothing tells what `%s` is; write it as `%s::<...>`",
                  textof (N (itemof (D (f->d)->generics, i))->a),
                  textof (D (f->d)->name));

    list_t l = listof (f->args, count);

    checkargs (f->d, l, pos);

    return l;
}

void
beginfit (struct fit *f, list_t explicit_, uint32_t pos)
{
    decl_t d = f->d;

    if (countof (D (d)->generics) > mostnames)
        fail (pos, "there are more than %d parameters in <>", mostnames);

    if (f->self && D (d)->impl)
        each (a, implargs (d, f->self))
            f->args[i_a] = a;

    fittrait (f);

    explicit (f, explicit_,
              countof (explicit_) == countof (D (d)->generics) ? 0
                                                               : D (d)->nimpl,
              pos);
}

/* Return the tree fn(...) that a value for the parameter N has to be like, or
   0.  ISITEM tells whether it can be a closure.  */
static node_t
signfor (node_t n, const struct fit *f, bool *isitem)
{
    const tree_t *x = N (n);

    *isitem = false;

    if (x->kind == n_sign)
        return n;

    int own
        = x->kind == n_name && !x->c ? nameat (D (f->d)->generics, x->a) : -1;

    if (own >= 0)
        each (b, N (itemof (D (f->d)->generics, own))->b)
            if (N (b)->kind == n_sign)
            {
                *isitem = true;

                return b;
            }

    return 0;
}

/* Return the function N for a parameter like the tree SIGN.  */
static val_t
fitfunction (struct fit *f, node_t n, node_t sign, bool isitem)
{
    list_t parts = N (sign)->a;
    uint32_t types_[countof (parts)];

    each (p, parts)
        types_[i_p] = typeof_ (p, f);

    val_t v = function (n, listof (types_, countof (parts)), isitem);

    /* It may tell more about the others, such as what it returns.  */
    infer (sign, v.t, f->d, f->args);

    return v;
}

/* Return the best type for the value VALUE of a parameter like the tree N, when
   F does not know all of it.  The elements of a list do not depend on how many
   there are.  */
static type_t
hint (node_t n, struct fit *f, node_t value)
{
    const tree_t *x = N (n), *y = N (value);

    if (x->kind == n_ref && y->kind == n_ref)
    {
        type_t t = hint (x->a, f, y->a);

        return t ? typeref (t, x->op) : 0;
    }

    if (x->kind != n_repeat || (y->kind != n_array && y->kind != n_repeat))
        return 0;

    type_t of = typeof_ (x->a, f);

    return of ? typeslice (of) : 0;
}

/* Set what the type WANT of the result N tells.  If this owns an object, the
   function makes an owner of a value, which then becomes one.  */
static void
inferwant (struct fit *f, node_t n, type_t want)
{
    const typeinfo_t *x = T (baseof (want));
    bool isowner = x->kind == t_struct && attrof (D (x->decl)->attrs, "dyn");
    uint32_t known[countof (D (f->d)->generics) + 1];

    memcpy (known, f->args, sizeof known);
    infer (n, want, f->d, f->args);

    for (uint32_t i = 0; isowner && i < countof (D (f->d)->generics); i++)
        if (!known[i] && T (f->args[i])->kind == t_dyn)
        {
            f->wish = T (f->args[i])->of;
            f->wishof = i;
            f->args[i] = 0;
        }
}

/* Values whose type a later use tells.  */

/* What makes one: a call of a function, or a struct or variant with the parts
   V.  It gets an empty block where the value belongs.  */
struct later
{
    struct fit f;
    val_t *v;
    uint32_t count;
    int variant; /* Of an enum, or -1.  */
    uint32_t block, next, local;
    uint32_t granted, pos;
};

static vec (struct later) laters;

/* Return the struct or enum that a value of F is, or 0 if this is not clear. */
static decl_t
headof (const struct fit *f)
{
    decl_t d = f->d;
    env_t e = { .mod = D (d)->mod, .feats = D (d)->feats };
    sym_t rest;

    if (D (d)->kind != n_fn)
        return d;

    node_t n = itemof (N (D (d)->node)->d, 0);

    if (D (d)->impl && N (n)->kind == n_name && !N (n)->c
        && !strcmp (textof (N (n)->a), "Self"))
    {
        n = N (D (d)->impl)->a;
        e.mod = D (d)->home;
    }

    if (N (n)->kind != n_name
        || (!N (n)->c && nameat (D (d)->generics, N (n)->a) >= 0))
        return 0;

    decl_t to = pathof (n, &e, &rest, NULL);

    return to && !rest && (D (to)->kind == n_struct || D (to)->kind == n_enum)
               ? to
               : 0;
}

/* Let the value of F with the COUNT parts V wait if its type is not known, and
   set TO to it.  Otherwise return false.  */
static bool
waits (struct fit *f, val_t *v, uint32_t count, int variant, uint32_t pos,
       val_t *to)
{
    bool isknown = true;

    fittrait (f);

    each (x, D (f->d)->generics)
    {
        (void)x;
        isknown &= f->args[i_x] != 0;
    }

    if (isknown)
        return false;

    val_t *all = take ((count + 1) * sizeof *all);
    uint32_t block = addblock (M), next = addblock (M);

    /* Its parts are computed here.  */
    for (uint32_t i = 0; i < count; i++)
        all[i] = v[i].o ? hold (v[i], pos) : v[i];

    type_t t = typelater (headof (f), laters.n);
    uint32_t l = temp (t, pos);

    jump (block);
    g->cur = next;
    g->haswaiting = true;
    push (&laters, (struct later){ *f, all, count, variant, block, next, l,
                                   g->granted, pos });

    *to = loadfrom (placeof (l), pos);

    return true;
}

void
settle (type_t t, type_t as, uint32_t pos)
{
    struct later x = laters.at[T (t)->value];
    uint32_t cur = g->cur, granted = g->granted, owned = g->owned.n;
    decl_t d = x.f.d;
    val_t v;

    if (T (as)->kind == t_later)
        fail (pos, "nothing tells the type of this yet");

    decl_t head = T (t)->decl;

    if (head && T (baseof (as))->decl != head)
        fail (pos, "expected `%s`, but this is `%s`", typetext (as),
              typetext (t));

    if (x.variant == -2)
        infer (itemof (N (D (d)->node)->d, 0), as, d, x.f.args);
    else
        each (a, T (baseof (as))->args)
            x.f.args[i_a] = a;

    g->cur = x.block;
    g->granted = x.granted;

    list_t list = allknown (&x.f, x.pos);

    if (x.variant == -2)
    {
        type_t self = x.f.self;

        if (!self && D (d)->impl)
            self = envof (d, 0, list).self;

        v = callinst (instof (d, self, list), x.v, x.count, x.pos);
    }
    else
        v = make (typenamed (x.variant < 0 ? t_struct : t_enum, d, list),
                  x.variant < 0 ? 0 : x.variant, x.v, x.count, x.pos);

    settype (t, v.t);

    for (uint32_t i = 0; i < M->locals.n; i++)
        M->locals.at[i].type = real (M->locals.at[i].type);

    storeto (placeof (x.local), v, x.pos);
    jump (x.next);
    g->cur = cur;
    g->granted = granted;

    /* What it needed on the way has moved.  */
    g->owned.n = owned;
}

void
closelater (void)
{
    for (uint32_t i = 0; i < M->locals.n; i++)
    {
        type_t t = real (M->locals.at[i].type);

        if (T (t)->kind == t_later)
            allknown (&laters.at[T (t)->value].f, laters.at[T (t)->value].pos);
    }
}

/* Compute COUNT values for the trees of types TYPES, and write them to TO.
   Numbers without a type wait for the others.  */
static void
fitall (struct fit *f, const node_t *types_, const node_t *values,
        uint32_t count, val_t *to)
{
    for (int late = 0; late < 2; late++)
        for (uint32_t i = 0; i < count; i++)
        {
            fittrait (f);

            type_t t = late && to[i].t ? 0 : typeof_ (types_[i], f);

            bool isitem;
            node_t sign = signfor (types_[i], f, &isitem);
            bool isfun = sign && isfunction (values[i]);

            /* What an object is made of has the types that this calls.  */
            if (!t && !to[i].t && !sign && f->wish && isfunction (values[i])
                && N (types_[i])->kind == n_name
                && nameat (D (f->d)->generics, N (types_[i])->a)
                       == (int)f->wishof)
            {
                to[i] = function (values[i], T (f->wish)->args, true);
                infer (types_[i], to[i].t, f->d, f->args);
                continue;
            }

            if (late ? to[i].t != 0 : !t && (isfun || isopen (values[i])))
                continue;

            to[i] = isfun ? fitfunction (f, values[i], sign, isitem)
                          : expr (values[i],
                                  t ? t : hint (types_[i], f, values[i]));

            if (!t)
                infer (types_[i], to[i].t, f->d, f->args);

            t = typeof_ (types_[i], f);

            if (!t)
                fail (pos_ (values[i]), "the type of this is not clear");

            to[i] = coerce (to[i], t, pos_ (values[i]));
            to[i] = holdbefore (to[i], values + i + 1, count - i - 1,
                                pos_ (values[i]));
        }
}

/* Return a new T of the parts V.  VARIANT is that of an enum.  */
val_t
make (type_t t, uint32_t variant, const val_t *v, uint32_t count, uint32_t pos)
{
    uint32_t l = temp (t, pos);

    makein (l, variant, v, count, pos);

    if (hasinv (t))
        invariant (placeof (l), 1, pos);

    return loadfrom (placeof (l), pos);
}

void
makein (uint32_t l, uint32_t variant, const val_t *v, uint32_t count,
        uint32_t pos)
{
    uint32_t dst = placeof (l), list = operands (v, count);

    add ((stmt_t){ .kind = s_make, .op = variant, .dst = dst, .list = list },
         pos);
}

/* Set those of the fields V of the struct D that are not there to what the one
   in PLACE has.  */
static void
fillup (decl_t d, uint32_t place, val_t *v, uint32_t pos)
{
    type_t t = baseof (placetype (place));
    const typeinfo_t *x = layout (t);
    bool ismoved = false;

    each (of, x->fields)
        ismoved |= !v[i_of].t && !layout (of)->iscopy;

    if (ismoved && x->isown)
        fail (pos, "a `%s` cannot be taken apart, as it has a function `drop`",
              typetext (t));

    if (ismoved)
    {
        /* The rest of it ends here.  */
        uint32_t l = keep (loadfrom (place, pos), pos);

        M->locals.at[l].isapart = true;
        place = placeof (l);
    }

    each (of, x->fields)
    {
        const tree_t *m = N (itemof (N (D (d)->node)->c, i_of));
        uint32_t from = stepto (again (place), p_field, i_of, of);

        if (v[i_of].t)
        {
            if (ismoved && layout (of)->isdrop)
                put (s_drop, pos)->place = from;

            continue;
        }

        if (!m->op && !sees (g->env.mod, D (d)->mod))
            fail (pos, "the field `%s` is private", textof (m->a));

        v[i_of] = isempty (of) ? (val_t){ 0, of } : loadfrom (from, pos);
    }
}

/* Return variant I of the enum D, or the struct D, with the values in LIST.
   They are in order, or have names.  */
static val_t
construct (decl_t d, int i, list_t list, bool isnamed, list_t explicit_,
           type_t want, uint32_t pos)
{
    const tree_t *x = N (D (d)->node);
    list_t parts = i < 0 ? x->c : N (itemof (x->c, i))->b;
    uint32_t count = countof (parts);
    struct fit f = { .d = d };
    node_t trees[count + 1], values[count + 1];
    val_t v[count + 1];
    uint32_t order[count + 1];
    bool canwait = g->canwait;

    g->canwait = false;

    if (i > 255)
        fail (pos, "an enum with values has at most 256 variants");

    memset (v, 0, sizeof v);

    uint32_t given = countof (list), base = 0;

    /* The fields that are left out come from another one.  */
    if (isnamed && given && !N (itemof (list, given - 1))->a)
    {
        node_t from = N (itemof (list, --given))->b;

        if (i >= 0)
            fail (pos_ (from),
                  "only a struct can have the rest of another one");

        base = derefall (place (from));

        type_t t = baseof (placetype (base));

        if (T (t)->decl != d)
            fail (pos_ (from), "this is a `%s`, and not a `%s`", typetext (t),
                  declpath (d));

        want = t;
    }

    if (base ? given > count : given != count)
        fail (pos, "there are %u values, and not %u", count, given);

    /* Without names, the fields have numbers, which can be used as names.  */
    if (count && !isnamed
        && (i < 0 ? strcmp (textof (N (itemof (parts, 0))->a), "0") != 0
                  : N (itemof (x->c, i))->op))
        fail (pos, "these values need names, as in `name: value`");

    explicit (&f, explicit_, 0, pos);

    if (want && T (baseof (want))->decl == d)
        for (uint32_t k = 0; k < countof (T (baseof (want))->args); k++)
            if (!f.args[k])
                f.args[k] = itemof (T (baseof (want))->args, k);

    for (uint32_t k = 0; k < given; k++)
    {
        node_t n = itemof (list, k);

        order[k] = k;

        if (isnamed)
        {
            uint32_t to = 0;

            while (to < count && N (itemof (parts, to))->a != N (n)->a)
                to++;

            if (to == count)
                fail (pos_ (n), "there is no field `%s`", textof (N (n)->a));

            for (uint32_t j = 0; j < k; j++)
                if (order[j] == to)
                    fail (pos_ (n), "the field `%s` is here twice",
                          textof (N (n)->a));

            order[k] = to;
            n = N (n)->b;
        }

        const tree_t *m = N (itemof (parts, order[k]));

        if (i < 0 && !m->op && !sees (g->env.mod, D (d)->mod))
            fail (pos_ (n), "the field `%s` is private", textof (m->a));

        values[k] = n;
        trees[k] = m->b;
    }

    fitall (&f, trees, values, given, v);

    val_t sorted[count + 1];

    memset (sorted, 0, sizeof sorted);

    for (uint32_t k = 0; k < given; k++)
        sorted[order[k]] = v[k];

    if (base)
        fillup (d, base, sorted, pos);

    val_t later;

    if (canwait && waits (&f, sorted, count, i < 0 ? -1 : i, pos, &later))
        return later;

    type_t t = typenamed (i < 0 ? t_struct : t_enum, d, allknown (&f, pos));

    needs (g->env.feats, layout (t)->feats, pos);

    return make (t, i < 0 ? 0 : i, sorted, count, pos);
}

/* Bind the parameters of D to LOCALS, or to the first ones without them.  */
void
bindparams (decl_t d, const uint32_t *locals)
{
    each (p, N (D (d)->node)->c)
        bindname (N (p)->a, N (p)->mark, locals ? locals[i_p] : i_p + 1);
}

/* Call function I with the values V.  */
val_t
callinst (inst_t i, val_t *v, uint32_t count, uint32_t pos)
{
    decl_t d = F (i)->decl;
    list_t attrs = D (d)->attrs;
    bool haspre = attrof (attrs, "pre"), haspost = attrof (attrs, "post");
    uint32_t locals[count + 1];

    needsunsafe (d, "calling", pos);

    /* Its instructions may be unknown to the processor that runs this.  */
    if (attrof (attrs, "target")
        && !attrof (D (F (g->inst)->decl)->attrs, "target"))
        needscap (bit (i_asm), print ("calling `%s`", textof (D (d)->name)),
                  pos);

    g->called = d;

    if (g->mode && !N (D (d)->node)->isconst && !attrof (attrs, "pure"))
        fail (pos, "a condition only calls functions that are `const` or "
                   "`#[pure]`");

    /* The caller has to make sure of what the function asks for.  */
    if (haspre || haspost)
    {
        for (uint32_t k = 0; k < count; k++)
        {
            locals[k] = keep (v[k], pos);
            v[k] = isempty (v[k].t)
                       ? v[k]
                       : (val_t){ opnd (layout (v[k].t)->iscopy ? v_copy
                                                                : v_move,
                                        placeof (locals[k])),
                                  v[k].t };
        }
    }

    env_t e = envof (d, F (i)->self, F (i)->args);

    if (haspre)
    {
        struct outside o = inside (e, 1, y_pre, pos);

        bindparams (d, locals);
        requireall (attrs, "pre");
        back (o);
    }

    stmt_t s = { .kind = s_call, .fn = i, .list = operands (v, count) };
    uint32_t l = addcall (s, F (i)->result, pos);

    if (haspost && l)
    {
        struct outside o = inside (e, 2, y_post, pos);

        bool isknown = true;

        each (p, N (D (d)->node)->c)
            if (layout (v[i_p].t)->iscopy)
                bindname (N (p)->a, N (p)->mark, locals[i_p]);
            else
                isknown = false;

        bindname (symof ("result"), 0, l);

        /* What needs a value that the call took is not known.  */
        if (isknown)
            requireall (attrs, "post");

        back (o);
    }

    return l ? loadfrom (placeof (l), pos) : (val_t){ 0, F (i)->result };
}

val_t
castto (val_t v, type_t t, uint32_t pos)
{
    if (v.t == t)
        return v;

    return give ((stmt_t){ .kind = s_cast, .a = v.o }, t, pos);
}

/* Call D, a function of C that takes more than it names, with the trees ARGS.
 */
static val_t
callopen (decl_t d, list_t args, uint32_t pos)
{
    list_t params = N (D (d)->node)->c;
    uint32_t count = countof (args), named = countof (params);
    inst_t i = instof (d, 0, 0);
    val_t v[count + 1];

    for (uint32_t k = 0; k < count; k++)
    {
        node_t n = itemof (args, k);

        v[k] = expr (n, k < named ? itemof (F (i)->params, k) : 0);

        if (k < named)
            v[k] = coerce (v[k], itemof (F (i)->params, k), pos_ (n));
        else
        {
            v[k].t = real (v[k].t);
            v[k] = coerce (v[k], baseof (fixed (v[k].t)), pos_ (n));

            const typeinfo_t *t = T (v[k].t);

            /* C has no smaller ones here.  */
            if ((t->kind == t_int && t->bits < 32) || t->kind == t_bool)
                v[k] = castto (v[k], ty_i32, pos_ (n));
            else if (t->kind == t_float && t->bits < 64)
                v[k] = castto (v[k], ty_f64, pos_ (n));
            else if ((t->kind != t_int && t->kind != t_float
                      && t->kind != t_ptr)
                     || isfat (v[k].t))
                fail (pos_ (n), "`...` only takes numbers and pointers");
        }

        v[k] = hold (v[k], pos_ (n));
    }

    return callinst (i, v, count, pos);
}

/* Return whether a value of the type FROM can be where a TO is wanted.  */
static bool
mayfit (type_t from, type_t to)
{
    const typeinfo_t *x = T (from), *y = T (to);

    if (from == to || from == ty_never || baseof (from) == baseof (to))
        return true;

    if (x->isopen)
        return T (baseof (to))->kind == t_int;

    if (x->kind != t_ref || y->kind != t_ref || (y->ismut && !x->ismut))
        return false;

    const typeinfo_t *a = T (x->of);

    return x->of == y->of
           || (a->kind == t_array && T (y->of)->kind == t_slice
               && a->of == T (y->of)->of)
           || (T (y->of)->kind == t_dyn && !isfat (from)
               && implements (x->of, T (y->of)->decl, T (y->of)->args));
}

/* The functions that a call may be for: the same one of a trait, in several
   impls with other arguments.  */
struct choice
{
    struct fit *f;
    uint32_t n;
};

/* Leave only those of C whose parameter I takes a T, or whose result is one if
   I is -1.  Without any, leave all if ISHINT.  */
static void
narrow (struct choice *c, int i, type_t t, bool ishint)
{
    bool good[c->n + 1];
    uint32_t left = 0;

    for (uint32_t k = 0; k < c->n; k++)
    {
        const tree_t *x = N (D (c->f[k].d)->node);
        node_t n = i < 0 ? itemof (x->d, 0) : N (itemof (x->c, i))->b;
        type_t to = n ? typeof_ (n, c->f + k) : ty_unit;

        good[k] = !to || (i < 0 ? to == t : mayfit (t, to));
        left += good[k];
    }

    if (!left && ishint)
        return;

    left = 0;

    for (uint32_t k = 0; k < c->n; k++)
        if (good[k])
            c->f[left++] = c->f[k];

    c->n = left;
}

/* Return which of the functions like D this call of a SELF is for: the
   arguments tell it, or the type WANT, or the bounds of the function in work.
   ARGS gets names for what had to run for this.  */
static decl_t
choose_ (decl_t d, type_t self, bool isobject, list_t *args, type_t want,
         uint32_t pos)
{
    struct choice c = { 0 };
    uint32_t most = 0;

    for (decl_t o = d; o; o = D (o)->next)
        most++;

    c.f = take (most * sizeof *c.f);

    for (decl_t o = d; o; o = D (o)->next)
    {
        c.f[c.n] = (struct fit){ .d = o, .self = self };
        beginfit (c.f + c.n++, 0, pos);
    }

    nums_t all = { 0 };

    each (a, *args)
        push (&all, a);

    for (uint32_t k = 0; k < all.n && c.n > 1; k++)
    {
        node_t a = all.at[k];

        if (isfunction (a))
            continue;

        /* A value without a type yet fits where one of its kind does.  */
        uint32_t l = keep (expr (a, 0), pos_ (a));
        sym_t name = symof (print ("argument %u", k));
        bool isopen = T (M->locals.at[l].type)->isopen;

        bindname (name, 0, l);
        all.at[k] = addnode (n_name, 0, pos_ (a), name, 0, 0, 0);
        narrow (&c, k + isobject, M->locals.at[l].type, false);

        if (isopen && c.n > 1)
            narrow (&c, k + isobject, ty_i32, true);
    }

    *args = listof (all.at, all.n);
    vecdrop (&all);

    if (!c.n)
        fail (pos, "no impl of `%s` for `%s` has a `%s` for these values",
              declpath (D (d)->trait), typetext (self), textof (D (d)->name));

    if (c.n > 1 && want)
        narrow (&c, -1, want, true);

    /* `T: Into<u32>` says which one a generic function means.  */
    each (g_, g->env.names)
        each (b, c.n > 1 && g->env.args && itemof (g->env.args, i_g_) == self
                     ? N (g_)->b
                     : 0)
        {
            sym_t rest;
            decl_t to
                = N (b)->kind == n_name ? pathof (b, &g->env, &rest, NULL) : 0;

            if (to != D (d)->trait)
                continue;

            type_t as = typedyn (to, boundargs (b, to, &g->env));

            for (uint32_t k = 0; k < c.n; k++)
                if (typedyn (to, traitargs (c.f[k].d, self)) == as)
                {
                    c.f[0] = c.f[k];
                    c.n = 1;
                }
        }

    if (c.n > 1)
        fail (pos,
              "nothing tells which `%s` of `%s` this is, as with a type for "
              "the result",
              textof (D (d)->name), declpath (D (d)->trait));

    return c.f[0].d;
}

/* Call D with the trees ARGS.  OBJECT is the place before the dot, or 0.  */
val_t
call (decl_t d, type_t self, list_t explicit_, uint32_t object, list_t args,
      type_t want, uint32_t pos)
{
    bool canwait = g->canwait;

    g->canwait = false;

    if (D (d)->next && self)
        d = choose_ (d, self, object != 0, &args, want, pos);

    const tree_t *x = N (D (d)->node);
    uint32_t count = countof (x->c), first = object != 0;
    struct fit f = { .d = d };
    node_t trees[count + 1], values[count + 1];
    val_t v[count + 1];

    memset (v, 0, sizeof v);

    if (D (d)->isextern && x->op && countof (args) >= count)
        return callopen (d, args, pos);

    if (countof (args) + first != count)
        fail (pos, "`%s` has %u parameters, and not %u", textof (D (d)->name),
              count - first, countof (args));

    needspublic (d, pos);

    if (D (d)->impl)
        mention (d, pos);

    f.self = self;
    beginfit (&f, explicit_, pos);

    if (itemof (x->d, 0))
        inferwant (&f, itemof (x->d, 0), want);

    for (uint32_t i = first; i < count; i++)
    {
        trees[i] = N (itemof (x->c, i))->b;
        values[i] = itemof (args, i - first);
    }

    fitall (&f, trees + first, values + first, count - first, v + first);

    val_t later;

    if (canwait && !object && itemof (x->d, 0)
        && N (itemof (x->d, 0))->kind != n_some
        && waits (&f, v, count, -2, pos, &later))
        return later;

    bool islater = object && T (placetype (object))->kind == t_later;

    if (islater)
        each (a, D (d)->generics)
            if (!f.args[i_a])
                fail (pos,
                      "nothing tells what `%s` is in the type of this, "
                      "which needs one at its `let`",
                      textof (N (a)->a));

    list_t list = allknown (&f, pos);

    if (!self && D (d)->impl)
        self = envof (d, 0, list).self;

    if (islater)
        settle (placetype (object), self, pos);

    if (object)
    {
        /* The object is borrowed last, so its arguments can read it.  */
        env_t e = envof (d, self, list);
        type_t t = resolve (N (itemof (x->c, 0))->b, &e);

        /* Its conditions read the arguments when it is borrowed already.  */
        if (attrof (D (d)->attrs, "pre"))
            for (uint32_t i = first; i < count; i++)
                v[i] = hold (v[i], pos);

        if (T (t)->kind == t_ref && placetype (object) != t)
        {
            if (T (t)->ismut)
            {
                needsmut (object, pos);
                guard (object, true, pos);
            }

            v[0] = refto (object, T (t)->ismut, pos);
        }
        else
            v[0] = loadfrom (object, pos);

        v[0] = coerce (v[0], t, pos);
    }

    return callinst (instof (d, self, list), v, count, pos);
}

/* Return 1 if two T are the same when their bytes are, and 2 if the first byte
   that differs also tells which one is less.  Return 0 for all others.  */
static uint32_t
plainness (type_t t)
{
    const typeinfo_t *x = layout (t);

    if (x->kind == t_refine || x->kind == t_array)
        return plainness (x->of);

    if (x->kind == t_bool || (x->kind == t_int && x->bits == 8 && !x->issigned))
        return 2;

    return x->kind == t_int || (x->kind == t_ptr && !isfat (t));
}

/* Return the value of the native function NAME, whose call has the path PATH.
   These are what no function could do.  */
static val_t
native (sym_t name, node_t path, list_t args, uint32_t pos)
{
    const char *text = textof (name);
    list_t types_ = N (path)->b;
    bool isone = countof (types_) == 1;

    if (!strcmp (text, "size_of") || !strcmp (text, "align_of"))
    {
        if (!isone || countof (args))
            fail (pos, "write `%s::<T>()`", text);

        const typeinfo_t *t = layout (resolve (itemof (types_, 0), &g->env));

        return number (ty_usize, *text == 's' ? t->size : t->align);
    }

    if (!strcmp (text, "root") && countof (args) == 1)
    {
        val_t v = expr (itemof (args, 0), 0);

        v = coerce (v, fixed (baseof (v.t)), pos);

        if (v.t != ty_f32 && v.t != ty_f64)
            fail (pos, "`root` is for f32 and f64");

        return give ((stmt_t){ .kind = s_un, .op = o_root, .a = v.o }, v.t,
                     pos);
    }

    if (!strcmp (text, "plain") && isone && !countof (args))
        return number (ty_u32,
                       plainness (resolve (itemof (types_, 0), &g->env)));

    if (!strcmp (text, "unset") && isone && !countof (args))
    {
        type_t t = resolve (itemof (types_, 0), &g->env);
        type_t of = baseof (t);

        needscap (bit (i_mem), "an array without values", pos);

        if (T (of)->kind != t_array || T (T (of)->of)->kind != t_int)
            fail (pos, "`unset` is for an array of integers");

        stmt_t s = { .kind = s_fill, .op = 1, .a = number (T (of)->of, 0).o };

        return moved (give (s, t, pos));
    }

    if (!strcmp (text, "copy") && countof (args) == 3)
    {
        val_t from = hold (expr (itemof (args, 0), 0), pos);

        if (T (from.t)->kind != t_ptr || isfat (from.t))
            fail (pos, "a pointer to the first value is expected");

        type_t of = T (from.t)->of;
        val_t to = hold (exprto (itemof (args, 1), typeptr (of, true)), pos);
        val_t n = exprto (itemof (args, 2), ty_usize);

        needscap (bit (i_mem), "copying memory", pos);

        stmt_t s = {
            .kind = s_copy, .a = from.o, .b = to.o, .list = operands (&n, 1)
        };

        add (s, pos);

        return (val_t){ 0, ty_unit };
    }

    if (!strcmp (text, "compare") && countof (args) == 3)
    {
        /* Which of two areas comes first, as `memcmp` tells.  */
        type_t bytes = typeptr (ty_u8, false);
        val_t a = hold (exprto (itemof (args, 0), bytes), pos);
        val_t b = hold (exprto (itemof (args, 1), bytes), pos);
        val_t n = exprto (itemof (args, 2), ty_usize);

        needscap (bit (i_mem), "comparing memory", pos);

        stmt_t s = {
            .kind = s_compare, .a = a.o, .b = b.o, .list = operands (&n, 1)
        };

        return give (s, ty_i32, pos);
    }

    if (!strcmp (text, "bits") && countof (args) == 1)
    {
        /* The bytes of a number, as another number of the same size.  */
        val_t v = expr (itemof (args, 0), 0);
        type_t t = baseof (v.t);
        type_t to = isone ? resolve (itemof (types_, 0), &g->env) : ty_u64;

        v = coerce (v, t = fixed (t), pos);

        const typeinfo_t *a = T (t), *b = T (to);

        if (a->kind > t_float || a->kind < t_bool || b->kind > t_float
            || b->kind < t_int || (isone && a->bits != b->bits))
            fail (pos, "`bits` is for two numbers of the same size");

        if (t == to)
            return v;

        if (a->kind == t_float && b->kind == t_int && !isone)
        {
            /* A hash needs 64 bits of any number.  */
            to = a->bits == 16   ? ty_u16
                 : a->bits == 32 ? ty_u32
                 : a->bits == 64 ? ty_u64
                                 : ty_u128;
        }

        uint8_t isfloat = a->kind == t_float || b->kind == t_float;

        v = give ((stmt_t){ .kind = s_cast, .op = isfloat, .a = v.o }, to, pos);

        return isone ? v : castto (v, ty_u64, pos);
    }

    if ((!strcmp (text, "slice_of") || !strcmp (text, "slice_mut"))
        && countof (args) == 2)
    {
        /* A slice from a pointer to its first element and its length.  */
        bool ismut = !strcmp (text, "slice_mut");
        val_t p = hold (expr (itemof (args, 0), 0), pos);
        val_t n = exprto (itemof (args, 1), ty_usize);

        needscap (bit (i_mem), "making a slice of a pointer", pos);

        if (T (p.t)->kind != t_ptr || isfat (p.t) || (ismut && !T (p.t)->ismut))
            fail (pos, "a pointer to the first element is expected");

        val_t v[] = { p, n };

        return make (typeref (typeslice (T (p.t)->of), ismut), 0, v, 2, pos);
    }

    if (!strcmp (text, "text_of") && countof (args) == 1)
    {
        /* A text is a slice of bytes, and only its type changes.  */
        val_t v = exprto (itemof (args, 0), typeref (typeslice (ty_u8), false));

        needscap (bit (i_mem), "bytes as a text without a check", pos);

        return moved (castto (v, typeref (ty_str, false), pos));
    }

    bool issize = !strcmp (text, "size_of_val");

    if ((issize || !strcmp (text, "align_of_val")) && countof (args) == 1)
    {
        uint32_t p = place (itemof (args, 0));

        if (T (placetype (p))->kind != t_ref)
            fail (pos, "`%s` needs a reference", text);

        p = deref (p);

        type_t t = placetype (p);
        const typeinfo_t *x = layout (t);

        if (x->kind == t_dyn)
            return tableword (p, issize ? 1 : 2, pos);

        if (issize && isunsized (x->kind))
        {
            val_t size = number (ty_usize,
                                 x->kind == t_str ? 1 : layout (x->of)->size);

            return operate (o_mulw, lengthof (p, pos), size, ty_usize, pos);
        }

        return number (ty_usize, issize             ? x->size
                                 : x->kind == t_str ? 1
                                                    : x->align);
    }

    if (!strcmp (text, "drop_at") && countof (args) == 1)
    {
        val_t at = expr (itemof (args, 0), 0);

        needscap (bit (i_mem), "ending a value behind a pointer", pos);

        if (T (at.t)->kind != t_ptr || !T (at.t)->ismut)
            fail (pos, "a pointer that can write is expected");

        type_t of = T (at.t)->of;

        if (T (of)->kind == t_slice)
            fail (pos, "this ends one value, and no slice");

        if (T (of)->kind == t_dyn)
            dropobject (at, pos);
        else if (layout (of)->isdrop)
            put (s_drop, pos)->place = deref (placeof (keep (at, pos)));

        return (val_t){ 0, ty_unit };
    }

    if (!strcmp (text, "tag") && countof (args) == 1 && !countof (types_))
    {
        /* The number of the variant that an enum has.  */
        uint32_t p = derefall (place (itemof (args, 0)));
        type_t t = baseof (placetype (p));

        if (T (t)->kind != t_enum)
            fail (pos, "only an enum has a `tag`");

        return castto (readtagof (p, t, pos), ty_u32, pos);
    }

    fail (pos, "this is no way to call the native function `%s`", text);
}

int
variantof (node_t n, type_t t)
{
    const tree_t *x = N (n);
    sym_t rest = x->a;

    t = baseof (t);

    if (T (t)->kind != t_enum)
        return -1;

    if (x->c)
    {
        decl_t d = pathof (n, &g->env, &rest, NULL);

        if (!strcmp (textof (N (x->c)->a), "Self") && !N (x->c)->c)
            d = T (baseof (g->env.self))->decl;

        if (d != T (t)->decl)
            fail (x->pos, "this is no variant of `%s`", typetext (t));
    }

    int i = memberof (T (t)->decl, rest);

    if (i < 0 && x->c)
        fail (x->pos, "`%s` has no variant `%s`", typetext (t), textof (rest));

    return i;
}

/* Return the value of the call N, or of a path without arguments.  LIST is
   what it gets, and ISNAMED tells whether these are fields.  */
val_t
apply (node_t path, list_t list, bool iscall, bool isnamed, type_t want,
       uint32_t pos)
{
    const tree_t *x = N (path);
    sym_t rest = 0;
    node_t owner = 0;

    if (iscall && !isnamed && (x->kind != n_name || findname (path)))
        return callvalue (place (path), list, pos);

    if (x->kind != n_name)
        fail (pos, "this is not a struct");

    if (!x->c && !strcmp (textof (x->a), "Self") && g->env.self)
    {
        /* Self has the arguments of the type.  */
        type_t t = baseof (g->env.self);

        if (T (t)->kind != t_struct)
            fail (pos, "Self is not a struct here");

        return construct (T (t)->decl, -1, list, isnamed, 0, t, pos);
    }

    decl_t d = pathof (path, &g->env, &rest, &owner);

    /* A module only has a meaning before `::`.  */
    if (d && D (d)->kind == n_mod && !x->c)
        d = ambient (x->a, g->env.mod);

    if (!d && !rest)
    {
        val_t v
            = iscall && !isnamed ? maketree (x->a, list, pos) : (val_t){ 0, 0 };

        if (v.t)
            return v;

        /* A variant needs no path where its enum is wanted.  */
        int i = want ? variantof (path, want) : -1;

        if (i >= 0)
            return construct (T (baseof (want))->decl, i, list, isnamed, 0,
                              want, pos);

        /* Those of a `#[bare]` enum need none at all.  */
        decl_t of = bareof (x->a, g->env.mod);

        if (of)
            return construct (of, memberof (of, x->a), list, isnamed, x->b, 0,
                              pos);

        fail (x->pos, "there is no `%s` here", textof (x->a));
    }

    if (rest)
    {
        type_t t = 0;
        const tree_t *before = N (owner);
        bool isname = before->kind == n_name;

        if (!d && isname && !before->c && iscall
            && !strcmp (textof (before->a), "atomic"))
        {
            if (!strcmp (textof (rest), "fence"))
                return fence (list, pos);

            if (!strcmp (textof (rest), "new"))
                return newatomic (
                    list, countof (before->b) ? resolve (owner, &g->env) : want,
                    pos);
        }

        /* The type before it may leave its arguments out.  */
        if (d && D (d)->kind == n_enum && memberof (d, rest) >= 0)
            return construct (d, memberof (d, rest), list, isnamed,
                              isname ? before->b : 0, want, pos);

        if (!d || !countof (D (d)->generics) || !isname || countof (before->b))
            t = resolve (owner, &g->env);

        if (t && T (baseof (t))->kind == t_enum
            && memberof (T (baseof (t))->decl, rest) >= 0)
            return construct (T (baseof (t))->decl,
                              memberof (T (baseof (t))->decl, rest), list,
                              isnamed, 0, baseof (t), pos);

        decl_t f = memberin (t ? t : typenamed (0, d, 0), rest);

        if (f && D (f)->kind == n_const && !isnamed)
        {
            if (!t)
                fail (x->pos, "write the arguments in <> of `%s`",
                      declpath (d));

            f = meantby (f, t, owner, &g->env, x->pos);

            val_t v = ownconst (f, t, pos);

            return iscall ? callvalue (placeof (keep (v, pos)), list, pos) : v;
        }

        if (!f || isnamed || D (f)->kind != n_fn)
            fail (x->pos, "`%s` has no %s `%s`",
                  t ? typetext (t) : declpath (d),
                  iscall ? "function" : "value", textof (rest));

        if (dropof (t ? t : typenamed (0, d, 0)) == f)
            fail (pos, "values are dropped at the end of their scope");

        if (!iscall)
            return funvalue (f, t, x->b, want, pos);

        return call (f, t, x->b, 0, list, want, pos);
    }

    if (D (d)->kind == n_struct && (iscall || !countof (N (D (d)->node)->c)))
        return construct (d, -1, list, isnamed, x->b, want, pos);

    if (iscall && !isnamed
        && (D (d)->kind == n_const || D (d)->kind == n_static))
        return callvalue (placeof (keep (expr (path, 0), pos)), list, pos);

    if (D (d)->isnative && !iscall)
        fail (x->pos, "a native function can only be called");

    if (D (d)->kind == n_fn && !iscall)
        return funvalue (d, 0, x->b, want, pos);

    if (D (d)->kind != n_fn || isnamed)
        fail (x->pos, "`%s` is not a value", declpath (d));

    if (N (D (d)->node)->ismacro)
        fail (x->pos, "a macro is called with `!`");

    if (D (d)->isnative)
        return native (D (d)->name, path, list, pos);

    return call (d, 0, x->b, 0, list, want, pos);
}

val_t
callnext (uint32_t object, uint32_t pos)
{
    needsmut (object, pos);
    guard (object, true, pos);

    val_t v = refto (object, true, pos);
    inst_t next = nextof (baseof (placetype (object)));
    stmt_t s = { .kind = s_call, .fn = next, .list = operands (&v, 1) };

    return loadfrom (indexof (give (s, F (next)->result, pos).o), pos);
}

/* Call the method of the tree X on the pointer in PLACE, a T, and set V to its
   result, or return false if it has none of this name.  */
static bool
callpointer (uint32_t p, type_t t, const tree_t *x, val_t *v)
{
    const typeinfo_t *y = T (t);
    const char *text = textof (x->b);
    uint32_t count = countof (x->c);

    if (!strcmp (text, "at") && count == 1)
    {
        val_t a = hold (loadfrom (p, x->pos), x->pos);
        val_t i = exprto (itemof (x->c, 0), ty_usize);
        *v = give ((stmt_t){ .kind = s_offset, .a = a.o, .b = i.o }, t, x->pos);

        return true;
    }

    /* The same for registers of a device, where each access counts.  */
    bool ispeek = !strcmp (text, "peek") && !count;

    if (ispeek || (!strcmp (text, "poke") && count == 1 && y->ismut))
    {
        needscap (bit (i_mem), "using the memory of a device", x->pos);

        if (!isscalar (y->of) || isfat (y->of)
            || T (baseof (y->of))->kind == t_ref)
            fail (x->pos, "`%s` is for numbers and pointers", text);

        val_t a = hold (loadfrom (p, x->pos), x->pos);
        val_t new = { 0 };
        uint32_t dst = 0;

        if (ispeek)
            dst = placeof (temp (y->of, x->pos));
        else
            new = exprto (itemof (x->c, 0), y->of);

        uint32_t at = deref (placeof (keep (a, x->pos)));

        add ((stmt_t){ .kind = s_atomic,
                       .op = ispeek ? at_peek : at_poke,
                       .dst = dst,
                       .place = at,
                       .a = new.o },
             x->pos);

        *v = ispeek ? (val_t){ opnd (v_copy, dst), y->of }
                    : (val_t){ 0, ty_unit };

        return true;
    }

    if (!strcmp (text, "read") && !count)
    {
        needscap (bit (i_mem), "reading through a pointer", x->pos);

        uint32_t l = temp (y->of, x->pos);

        storeto (placeof (l), (val_t){ opnd (v_copy, deref (p)), y->of },
                 x->pos);

        *v = loadfrom (placeof (l), x->pos);

        return true;
    }

    if (!strcmp (text, "write") && count == 1 && y->ismut)
    {
        needscap (bit (i_mem), "writing through a pointer", x->pos);
        storeto (deref (p), exprto (itemof (x->c, 0), y->of), x->pos);

        *v = (val_t){ 0, ty_unit };

        return true;
    }

    return false;
}

/* Return the value of `object.name (arguments)`.  */
val_t
callmethod (node_t n, type_t want)
{
    const tree_t *x = N (n);
    uint32_t p = place (x->a), last = 0;
    const char *text = textof (x->b);

    for (;;)
    {
        type_t t = placetype (p);
        bool islater = T (t)->kind == t_later;

        t = islater ? t : fixed (t);

        decl_t d = methodof (t, x->b);

        if (islater && (!d || D (d)->next))
            fixed (t);

        if (!d && T (t)->kind == t_refine)
        {
            t = baseof (t);
            d = methodof (t, x->b);
        }

        /* An array can do what its slice can.  */
        if (!d && T (t)->kind == t_array)
        {
            type_t slice = typeslice (T (t)->of);

            d = methodof (slice, x->b);
            t = d ? slice : t;
        }

        /* A reference can be copied when nothing is known of its value.  */
        if (!d && last && T (t)->kind != t_ref && isunsized (T (t)->kind)
            && copymethod (placetype (last), x->b))
        {
            p = last;
            t = placetype (p);
            d = copymethod (t, x->b);
        }

        if (d)
        {
            node_t params = N (D (d)->node)->c;

            if (!countof (params)
                || strcmp (textof (N (itemof (params, 0))->a), "self"))
                fail (x->pos, "`%s` has no parameter `self`", text);

            if (islater)
                return call (d, 0, x->d, p, x->c, want, x->pos);

            if (dropof (t) == d)
                fail (x->pos, "values are dropped at the end of their scope");

            return call (d, t, x->d, p, x->c, want, x->pos);
        }

        const typeinfo_t *y = T (t);

        if (y->kind == t_dyn)
            return callobject (p, x->b, x->c, x->pos);

        val_t v;

        if (y->kind == t_gen && !strcmp (text, "next") && !countof (x->c))
            return callnext (p, x->pos);

        if (t == ty_tree)
            return asktree (p, x->b, x->c, x->pos);

        if (y->kind == t_atomic && callatomic (p, x->b, x->c, x->pos, &v))
            return v;

        /* What native types can do.  */
        if ((y->kind == t_slice || y->kind == t_array || y->kind == t_str)
            && !strcmp (text, "len") && !countof (x->c))
            return lengthof (p, x->pos);

        if (y->kind == t_str && !strcmp (text, "bytes") && !countof (x->c))
        {
            /* A text is a slice of bytes, and only its type changes.  */
            v = refto (p, false, x->pos);

            return moved (
                castto (v, typeref (typeslice (ty_u8), false), x->pos));
        }

        if (y->kind == t_ptr && !isfat (t) && callpointer (p, t, x, &v))
            return v;

        if (y->kind != t_ref)
        {
            uint32_t inner = through (p, x->pos);

            if (!inner)
                fail (x->pos, "`%s` has no function `%s`",
                      typetext (placetype (p)), text);

            p = inner;
            last = 0;
            continue;
        }

        last = p;
        p = deref (p);
    }
}
