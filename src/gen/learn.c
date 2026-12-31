/* learn.c - Types that only a later use tells.

   Part of the LEM project, under the MIT License.
   SPDX-License-Identifier: MIT.

   `Vec::new ()` or `|x| x + 1` may say too little for a type.  Then the body of
   the function is generated once more only to look for what tells it.  This
   trial keeps none of its code, leaves out each statement that fails, and
   learns from the others.  It is repeated as long as something new makes more
   of them clear.  In the end, the function is generated with what is known.  */

#include "gen/gen.h"

struct learning *learning;

void
found (node_t n, uint32_t what)
{
    uint32_t *at = mapat (&learning->known, n);

    learning->nnew += *at != what;
    *at = what;
}

/* Return whether T is made of a closure.  That may change from one trial to the
   next.  */
static bool
hasclosure (type_t t)
{
    const typeinfo_t *x = T (t);

    if (x->kind == t_closure || (x->kind == t_array && hasclosure (x->of)))
        return true;

    each (a, x->args)
        if (hasclosure (a))
            return true;

    return false;
}

uint32_t
knownof (node_t n)
{
    type_t t = mapget (&learning->known, n);

    return t && learning->isprobing && hasclosure (t) ? 0 : t;
}

uint32_t
learned (node_t n)
{
    uint32_t known = knownof (n);

    if (known || learning->isfinal)
        return known;

    if (!learning->isprobing)
    {
        /* Begin again, as a trial.  */
        learning->isasked = istrial = true;
        leave ();
    }

    learning->nmissing++;

    return 0;
}

/* Return T with what is known by now in place of what follows later, or 0 if
   something is still open.  */
static type_t
settled (type_t t)
{
    t = kept (t);

    const typeinfo_t *x = T (t);
    uint32_t n = countof (x->args), args[n + 1];
    type_t of = 0;

    if (x->isopen)
        return 0;

    switch (x->kind)
    {
    case t_struct:
    case t_enum:
    case t_tuple:
        for (uint32_t i = 0; i < n; i++)
            if (!(args[i] = settled (itemof (T (t)->args, i))))
                return 0;

        return !n ? t
               : T (t)->kind == t_tuple
                   ? typetuple (listof (args, n))
                   : typenamed (T (t)->kind, T (t)->decl, listof (args, n));

    case t_ref:
    case t_ptr:
    case t_slice:
    case t_array:
    case t_range:
        of = settled (x->of);
        x = T (t);

        return !of                  ? 0
               : x->kind == t_ref   ? typeref (of, x->ismut)
               : x->kind == t_ptr   ? typeptr (of, x->ismut)
               : x->kind == t_slice ? typeslice (of)
               : x->kind == t_range ? typerange (of)
                                    : typearray (of, x->value);
    }

    return t;
}

bool
isclear (type_t t)
{
    return !learning->isprobing || settled (t) == real (t);
}

type_t
later (node_t n, decl_t head)
{
    type_t t = typelater (head, n);

    push (&learning->open, t);

    return t;
}

void
settle (type_t t, type_t as)
{
    decl_t head = T (t)->decl;

    as = kept (as);

    if (as == t || (head && T (baseof (as))->decl != head))
        leave ();

    settype (t, as);
}

bool
adapt (type_t a, type_t b)
{
    type_t of = settled (a), as = settled (b);

    a = of ? of : real (a);
    b = as ? as : real (b);

    const typeinfo_t *x = T (a), *y = T (b);

    if (a == b)
        return true;

    if (x->kind == t_later)
        settle (a, b);
    else if (y->kind == t_later)
        settle (b, a);
    else if ((x->isopen && y->kind == t_int) || (y->isopen && x->kind == t_int))
        settype (x->isopen ? a : b, x->isopen ? b : a);
    else if ((of && as) || x->kind != y->kind || x->decl != y->decl
             || !x->of != !y->of || countof (x->args) != countof (y->args))
        return false;
    else
    {
        if (x->of && !adapt (x->of, y->of))
            return false;

        each (p, T (a)->args)
            if (!adapt (p, itemof (T (b)->args, i_p)))
                return false;
    }

    return true;
}

bool
isalike (type_t a, type_t b)
{
    return a == b || (learning->isprobing && adapt (a, b));
}

/* Hide what the names of the pattern N would hide, as they have no value.  */
static void
hide (node_t n)
{
    if (!n)
        return;

    const tree_t *x = N (n);
    list_t parts
        = x->kind == n_part || x->kind == n_fields                       ? x->b
          : x->kind == n_tuple || x->kind == n_array || x->kind == n_alt ? x->a
                                                                         : 0;

    if (x->kind == n_bind)
        bindname (x->a, x->mark, 0);

    if (x->kind == n_bind || x->kind == n_init)
        hide (x->b);
    else if (x->kind == n_ref)
        hide (x->a);

    each (p, parts)
        hide (p);
}

/* Try what is in N, which failed itself.  */
static void
trywithin (node_t n)
{
    if (!n)
        return;

    const tree_t *x = N (n);
    uint32_t nvars = g->vars.n;

    switch (x->kind)
    {
    case n_with:
    case n_set:
        trywithin (x->b);
        break;

    case n_let:
        trywithin (x->c);
        hide (x->a);
        return;

    case n_return:
        trywithin (x->a);
        break;

    case n_if:
        if (x->c)
            try_ (x->c, 0, NULL);

        try_ (x->b, 0, NULL);
        break;

    case n_while:
        try_ (x->b, 0, NULL);
        break;

    case n_loop:
        try_ (x->a, 0, NULL);
        break;

    case n_for:
        hide (x->a);
        try_ (x->c, 0, NULL);
        break;

    case n_match:
        each (a, x->b)
        {
            hide (N (a)->a);
            try_ (N (a)->c, 0, NULL);
            g->vars.n = nvars;
        }
        break;
    }

    g->vars.n = nvars;
}

bool
try_ (node_t n, type_t want, val_t *v)
{
    struct gen *me = g, old = *g;
    trap_t t;

    if (trapped (&t))
    {
        if (v)
            *v = expr (n, want);
        else
            statement (n);

        untrap (&t);

        return true;
    }

    untrap (&t);

    while (g != me)
        finish ();

    /* The lists may have moved, but have as much as before.  */
#define same(list) old.list.at = g->list.at, old.list.cap = g->list.cap
    same (vars);
    same (loops);
    same (owned);
    same (scopes);
    same (indexed);
#undef same
    *g = old;
    g->cur = addblock (M);

    /* A block inside did this already.  */
    if (!learning->isdone)
        trywithin (n);

    learning->isdone = false;

    return false;
}

/* Make the function I once, and return whether it has no error.  */
static bool
once (inst_t i)
{
    struct gen *outer = g;
    trap_t t;

    istrial = learning->isprobing;
    learning->nnew = learning->nmissing = 0;
    learning->nfuns = learning->open.n = 0;

    bool good = trapped (&t);

    if (good)
        bodyof (i);

    untrap (&t);

    while (g != outer)
        finish ();

    istrial = false;

    for (uint32_t k = 0; k < learning->open.n; k++)
    {
        type_t as = settled (learning->open.at[k]);

        if (as)
            found (T (learning->open.at[k])->value, as);
    }

    return good;
}

void
generate (inst_t i)
{
    struct learning own = { 0 }, *before = learning;
    bool wastrial = istrial;

    learning = &own;

    bool good = once (i);

    if (!good && own.isasked)
    {
        own.isprobing = true;

        do
            once (i);
        while (own.nnew && (own.nnew < own.nmissing || own.nfuns));

        own.isprobing = false;
        own.isfinal = true;
        good = once (i);
    }

    mapdrop (&own.known);
    mapdrop (&own.funs);
    vecdrop (&own.open);
    learning = before;
    istrial = wastrial;

    if (!good)
        leave ();
}
