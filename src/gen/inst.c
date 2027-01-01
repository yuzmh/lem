/* inst.c - Functions with known types, and constants.

   Part of the Melo project, under the MIT License.
   SPDX-License-Identifier: MIT.  */

#include "gen/gen.h"
#include <string.h>

/* Instances.  */

__typeof__ (insts) insts;

/* The loans of all parameters are in one number.  */
#define mostparams 60

/* A function that needs itself with ever larger types gets one that is deeper,
   or has a longer name, each time.  */
#define mostdepth 100
#define mostname 8000

/* Return whether the tree N has a `yield` that is not in a function in it.  */
static bool
yields (node_t n, void *data)
{
    uint8_t kind = N (n)->kind;

    return kind == n_yield
           || (kind != n_closure && kind != n_fn && anypart (n, yields, data));
}

/* Return what the generator that D returns gives, or 0 if D has no `yield`:
   `-> impl Iter<u32>`.  */
static type_t
givenbody (decl_t d, const env_t *e)
{
    const tree_t *x = N (D (d)->node);
    list_t bounds = N (itemof (x->d, 0))->a;
    node_t body = itemof (x->d, 1);

    if (countof (bounds) != 1 || !isloopbound (itemof (bounds, 0), e))
        return 0;

    readlate (body);

    return yields (body, NULL)
               ? resolve (itemof (N (itemof (bounds, 0))->b, 0), e)
               : 0;
}

/* Make the functions of the generator that I returns, which gives an OF.  */
static void
generator (inst_t i, type_t of)
{
    instinfo_t *f = F (i);
    const tree_t *x = N (D (f->decl)->node);
    decl_t trait = needrole (r_next, x->pos);
    uint32_t number = gens.n++;

    type_t t = typegen (of, number, f->name);
    type_t self = typeref (t, true);

    /* Its `next` returns what that of the trait does.  */
    env_t e = traitenv (trait, 0, listof (&of, 1));
    node_t next_ = itemof (N (D (trait)->node)->c, 0);
    type_t result = resolve (itemof (N (next_)->d, 0), &e);
    inst_t body = insts.n++, next = insts.n++;

    f->result = t;
    f->maker = number;
    f->part = g_make;
    *F (body) = *f;
    F (body)->result = result;
    F (body)->part = g_body;
    *F (next) = (instinfo_t){ .name = print ("next of %s", f->name),
                              .params = listof (&self, 1),
                              .result = result,
                              .inlining = in_hint,
                              .lends = { 0, 1 },
                              .maker = number,
                              .part = g_next };
    gens.at[number] = (struct maker){
        .make = i, .body = body, .next = next, .type = t, .of = of
    };
}

/* Return whether a T is a reference or a function, or nothing: `Option<&U>`.
   That is a pointer which can be null.  */
static bool
ismaybe (type_t t)
{
    if (T (t)->kind != t_enum || layout (t)->size != target.word
        || countof (T (t)->fields) != 2)
        return false;

    list_t a = T (itemof (T (t)->fields, 0))->args;
    list_t b = T (itemof (T (t)->fields, 1))->args;

    if (countof (a) + countof (b) != 1)
        return false;

    uint8_t kind = T (itemof (countof (a) ? a : b, 0))->kind;

    return kind == t_ref || kind == t_fn;
}

/* Return how a T has the trait of D, as `<u8 as From<bool>>`.  */
static const char *
asimpl (decl_t d, type_t t)
{
    type_t as = typedyn (D (d)->trait, traitargs (d, t));

    return print ("<%s as %s>", typetext (t), typetext (as) + strlen ("dyn "));
}

/* Make I the function D for SELF and ARGS, up to its signature.  */
static void
declare (inst_t i, decl_t d, type_t self, list_t args)
{
    instinfo_t *f = F (i);
    const tree_t *x = N (D (d)->node);
    env_t e = envof (d, self, args);
    uint32_t n = countof (x->c), params[n + 1];
    const char *text = "";

    f->state = st_bad;
    f->istried = learning && learning->isprobing;
    f->pos = here;

    for (uint32_t k = 0; k < n; k++)
    {
        params[k] = resolve (N (itemof (x->c, k))->b, &e);

        /* The arguments that are left.  */
        if (x->ismacro && k == n - 1 && T (params[k])->kind == t_slice)
            params[k] = typeref (params[k], false);

        uint8_t kind = T (params[k])->kind;

        if (isunsized (kind) || kind == t_value)
            fail (pos_ (itemof (x->c, k)), "a parameter needs a known size");

        layout (params[k]);
    }

    f->decl = d;
    f->self = e.self;
    f->args = args;
    f->params = listof (params, n);

    node_t result = itemof (x->d, 0);
    bool issome = result && N (result)->kind == n_some;

    if (issome && (!itemof (x->d, 1) || attrof (D (d)->attrs, name_post)))
        fail (x->pos, "`impl` as a result needs a body, and no `post`");

    f->result = issome ? 0 : result ? resolve (result, &e) : ty_unit;

    if (!issome)
        layout (f->result);

    f->isextern = D (d)->isextern;
    f->inlining = inliningof (D (d)->attrs);

    for (uint32_t k = D (d)->nimpl; k < countof (args); k++)
        text = print ("%s%s%s", text, *text ? ", " : "",
                      typetext (itemof (args, k)));

    const char *own = attrtext (D (d)->attrs, name_name);

    f->isnamed = f->isextern || own || attrof (D (d)->attrs, name_expose);
    f->isweak = attrof (D (d)->attrs, name_weak) != 0;

    if (f->isnamed)
        f->name = own ? own : textof (D (d)->name);
    else if (e.self && D (d)->trait && countof (D (D (d)->trait)->generics))
        f->name = print ("%s::%s", asimpl (d, e.self), textof (D (d)->name));
    else if (e.self && D (d)->impl)
        f->name = print ("%s::%s", typetext (e.self), textof (D (d)->name));
    else
        f->name = declpath (d);

    if (*text)
        f->name = print ("%s<%s>", f->name, text);

    bool isdeep = e.self && T (e.self)->depth > mostdepth;

    each (a, args)
        isdeep |= T (a)->depth > mostdepth;

    if (isdeep || strlen (f->name) > mostname)
        fail (x->pos, "this function needs itself with ever larger types");

    if (n > mostparams)
        fail (x->pos, "a function has at most %d parameters", mostparams);

    if (f->isextern)
    {
        f->lends[0] = ~UINT64_C (0);

        for (uint32_t k = 0; k <= n; k++)
        {
            type_t t = k < n ? params[k] : f->result;

            if (!isempty (t) && (!isscalar (t) || isfat (t)) && !ismaybe (t))
                fail (x->pos, "a function of another language only takes and "
                              "returns numbers and pointers, also in an "
                              "`Option`");
        }

        f->effects = ef_all;

        if (attrof (D (d)->attrs, name_pure))
            f->effects &= ~(ef_write | ef_other);

        if (attrof (D (d)->attrs, name_no_alloc))
            f->effects &= ~ef_alloc;

        if (attrof (D (d)->attrs, name_no_panic))
            f->effects &= ~ef_panic;
    }

    f->state = f->isextern ? st_done : st_new;

    if (!issome)
        return;

    type_t given = givenbody (d, &e);

    if (given)
        generator (i, given);
    else
        ensure (i, st_owned);
}

inst_t
instof (decl_t d, type_t self, list_t args)
{
    uint64_t key = hashof (&d, sizeof d, self);

    each (a, args)
        key = hashof (&a, sizeof a, key);

    key |= 1;

    uint32_t *at = mapat (maps + m_insts, key);
    inst_t i = *at;

    if (i)
    {
        F (i)->istried &= learning && learning->isprobing;

        /* What the result is follows from the body, which is in work.  */
        if (!F (i)->result)
            fail (N (D (d)->node)->pos,
                  "the result of `%s` depends on itself; write its type",
                  textof (D (d)->name));

        return i;
    }

    i = *at = insts.n++;

    trap_t t;

    if (!trapped (&t))
    {
        /* This may be a trial, which tells nobody, so the next one tries it
           again.  */
        untrap (&t);
        F (i)->state = st_bad;
        *mapat (maps + m_insts, key) = 0;
        leave ();
    }

    declare (i, d, self, args);
    untrap (&t);

    return i;
}

bool
onlygiven (inst_t i)
{
    const instinfo_t *f = F (i);
    node_t result = f->decl ? itemof (N (D (f->decl)->node)->d, 0) : 0;

    if (!result || N (result)->kind == n_some)
        return false;

    /* So it has no reference either if what is in <> had none.  */
    uint32_t n = countof (f->args), args[n + 1];

    each (a, f->args)
        args[i_a] = T (a)->kind != t_value && borrowing (a) ? ty_u8 : a;

    env_t e = envof (f->decl, f->self, listof (args, n));
    bool wastrial = istrial, isgood = false;
    trap_t t;

    istrial = true;

    if (trapped (&t))
        isgood = !borrowing (resolve (result, &e));

    untrap (&t);
    istrial = wastrial;

    return isgood;
}

inst_t
nextof (type_t t)
{
    return gens.at[T (t)->value].next;
}

inst_t
glueof (type_t t)
{
    uint32_t *at = mapat (maps + m_glues, t);

    if (*at)
        return *at;

    inst_t i = *at = insts.n++;
    uint32_t p = typeptr (t, true);

    *F (i) = (instinfo_t){ .form = i_glue,
                           .glue = t,
                           .params = listof (&p, 1),
                           .result = ty_unit,
                           .name = print ("drop %s", typetext (t)) };

    return i;
}

bool
isvarying (inst_t i)
{
    decl_t d = F (i)->decl;

    return d && D (d)->isextern && D (d)->node && N (D (d)->node)->op;
}

void
ensure (inst_t i, uint8_t state)
{
    static uint32_t depth;
    instinfo_t *f = F (i);

    if (f->state == st_bad)
        leave ();

    /* The steps of a generator are made from its body, and nothing calls that.
       So it stays as it is before the passes, whoever comes first.  */
    if (f->maker && f->part == g_body && state > st_owned)
        state = st_owned;

    if (f->state >= state || f->state == st_work)
        return;

    struct gen *before = g;
    uint32_t level = depth;
    uint8_t from = f->state;
    struct wrong *outer = holder, error = { 0 };
    bool wastrial = istrial;
    trap_t t;

    if (depth > 2000)
        fail (0, "functions need one another too deeply, up to `%s`", f->name);

    /* What is wrong with a function of another cask for these types is an error
       where somebody asks for it.  */
    if (from < st_work && f->decl)
        holder = isours (f->decl) ? NULL : outer ? outer : &error;

    if (!trapped (&t))
    {
        while (g != before)
            finish ();

        holder = outer;
        istrial = wastrial;
        f = F (i);

        if (error.text)
        {
            report (f->pos, "%s", error.text);
            note (error.pos, "in `%s`", f->name);
        }

        if (from < st_work && f->decl && !holder)
            tellmacro (f->decl);

        untrap (&t);
        depth = level;
        f->state = st_bad;
        leave ();
    }

    /* A trial of the caller is none of this function, which is made only
       once.  */
    istrial = false;
    depth++;
    f->state = st_work;

    /* What a generator does was checked in its body.  */
    bool isstep = f->part == g_next
                  || (f->form == i_glue && T (f->glue)->kind == t_gen);

    if (from == st_new)
    {
        /* That of a closure came with it.  */
        if (!f->mir)
            generate (i);

        flow (f->mir);

        f->summary = isstep ? su_known : su_open;
        f->state = st_made;
    }

    if (from < st_work && state > st_made)
    {
        f->state = st_work;

        if (!isstep)
            own (i);

        inlines (i);
        f->state = st_owned;
    }

    if (state == st_done)
    {
        complete (i);
        owneffects (i);
    }

    istrial = wastrial;
    holder = outer;
    depth--;
    untrap (&t);
}

uint32_t
blobof (node_t n, type_t t, const env_t *e)
{
    inst_t i = insts.n++;

    *F (i) = (instinfo_t){
        .form = i_expr, .expr = n, .env = *e, .result = t, .name = "constant"
    };

    const typeinfo_t *x = layout (t);
    void *to = take (x->size + 16);

    ensure (i, st_done);
    evaluate (i, NULL, to, pos_ (n));
    blobs.at[blobs.n] = (blob_t){ to, x->size, x->align, t };

    return blobs.n++;
}

uint64_t
numberof (node_t n, type_t t, const env_t *e)
{
    const tree_t *x = N (n);
    uint64_t v = 0;

    if (T (baseof (t))->kind != t_int && t != ty_bool)
        fail (x->pos, "only integers and bool can be here");

    if (T (baseof (t))->bits > 64)
        fail (x->pos, "at most 64 bits can be here");

    if (x->kind == n_int && !x->b && ints.at[x->a] <= (uwide_t)typemax (t))
        return ints.at[x->a];

    uint32_t i = blobof (n, t, e);
    const blob_t *b = blobs.at + i;

    memcpy (&v, b->at, b->size);

    return wrap (baseof (t), v);
}

uint32_t
valueof (decl_t d)
{
    declinfo_t *i = D (d);
    const tree_t *x = N (i->node);
    env_t e = { .mod = i->mod, .feats = i->feats };

    if (i->state == 2)
        return i->blob;

    if (i->state == 1)
        fail (x->pos, "the value of `%s` needs itself", declpath (d));

    /* Its error is already there.  */
    if (i->state == 3)
        leave ();

    trap_t trap;

    if (!trapped (&trap))
    {
        untrap (&trap);
        i->state = 3;
        leave ();
    }

    i->state = 1;
    i->type = resolve (x->b, &e);

    const typeinfo_t *t = layout (i->type), *b = T (baseof (i->type));

    if (i->isextern)
    {
        i->state = 2;
        untrap (&trap);

        return 0;
    }

    if (t->isdrop || b->kind == t_ptr || b->kind == t_tree)
        fail (x->pos, "a `%s` cannot be a constant", typetext (i->type));

    /* All threads see the same one.  */
    const char *why = x->kind == n_static && !x->op && roleof (r_send)
                          ? notsent (i->type)
                          : NULL;

    if (why)
        fail (x->pos, "%s", why);

    i->blob = blobof (x->c, i->type, &e);

    node_t align = attrof (i->attrs, name_align);

    if (align && attrnumber (align, 4096) > blobs.at[i->blob].align)
        blobs.at[i->blob].align = attrnumber (align, 4096);

    i->state = 2;
    untrap (&trap);

    return i->blob;
}

node_t
intrait (decl_t d)
{
    list_t items = D (d)->trait ? N (D (D (d)->trait)->node)->c : 0;
    int i = nameat (items, D (d)->name);

    return i < 0 ? 0 : itemof (items, i);
}

env_t
signenv (decl_t d, type_t self)
{
    env_t e = traitenv (D (d)->trait, self, traitargs (d, self));

    /* The impl chose the types, so they are as good as it may be.  */
    e.feats = D (d)->feats;
    e.of = D (d)->of;

    return e;
}

/* Check the signature that an impl gives for each function of its trait.  */
static void
checkimpl (decl_t d)
{
    decl_t trait = D (d)->trait;

    if (!trait)
        return;

    node_t want = intrait (d);

    if (!want)
        fail (pos_ (D (d)->node), "the trait `%s` has no function `%s`",
              declpath (trait), textof (D (d)->name));

    if (N (want)->kind != D (d)->kind)
        fail (pos_ (D (d)->node), "`%s` is something else in the trait `%s`",
              textof (D (d)->name), declpath (trait));

    if (D (d)->kind == n_type)
        return;

    if (D (d)->kind == n_fn
        && countof (N (D (d)->node)->c) != countof (N (want)->c))
        fail (pos_ (D (d)->node), "`%s` has %u parameters in the trait `%s`",
              textof (D (d)->name), countof (N (want)->c), declpath (trait));

    node_t cap = attrof (D (d)->attrs, name_unsafe);
    node_t given = attrof (N (want)->attrs, name_unsafe);

    /* Who only knows the trait has to know what is unsafe.  */
    if ((cap && featset (cap) & ~(given ? featset (given) : 0))
        || attrof (D (d)->attrs, name_target))
        fail (pos_ (D (d)->node),
              "`%s` is not unsafe like this in the trait `%s`",
              textof (D (d)->name), declpath (trait));

    type_t self = selfof (d);

    if (!self || attrof (D (trait)->attrs, name_open)
        || (D (d)->kind == n_fn && countof (N (D (d)->node)->b)))
        return;

    env_t mine = envof (d, self, implargs (d, self));
    env_t other = signenv (d, mine.self);
    const tree_t *a = N (D (d)->node), *b = N (want);

    if (a->kind == n_const)
    {
        if (resolve (a->b, &mine) != resolve (b->b, &other))
            fail (a->pos, "`%s` has another type than in the trait `%s`",
                  textof (D (d)->name), declpath (trait));

        return;
    }

    bool good = countof (a->c) == countof (b->c)
                && !itemof (a->d, 0) == !itemof (b->d, 0);

    if (good)
        each (x, a->c)
            good &= resolve (N (x)->b, &mine)
                    == resolve (N (itemof (b->c, i_x))->b, &other);

    if (good && itemof (b->d, 0) && N (itemof (b->d, 0))->kind == n_some)
    {
        /* Any type that fits.  That of another `impl` is only known with its
           body.  */
        if (N (itemof (a->d, 0))->kind == n_some)
            return;

        type_t t = resolve (itemof (a->d, 0), &mine);

        each (y, N (itemof (b->d, 0))->a)
            needsfit (t, y, &other, a->pos);

        return;
    }

    if (good && itemof (a->d, 0))
        good = N (itemof (a->d, 0))->kind != n_some
               && resolve (itemof (a->d, 0), &mine)
                      == resolve (itemof (b->d, 0), &other);

    if (!good)
        fail (a->pos, "`%s` has other types than in the trait `%s`",
              textof (D (d)->name), declpath (trait));
}

void
checkdecl (decl_t d)
{
    declinfo_t *i = D (d);
    env_t e = { .mod = i->mod, .feats = i->feats };

    type_t self = i->impl ? selfof (d) : 0;
    bool isopen = i->impl && !self;

    here = pos_ (i->node);

    if (i->kind == n_fn || i->kind == n_trait || i->kind == n_struct
        || i->kind == n_enum || (i->kind == n_type && !i->impl)
        || (i->kind == n_const && isopen))
        checkonce (d, i->kind == n_trait
                          || (i->kind == n_fn && !i->native
                              && (isopen || countof (N (i->node)->b))));

    if (i->impl)
        checkalone (d);

    switch (i->kind)
    {
    case n_struct:
    case n_enum:
        if (!countof (i->generics))
            layout (typenamed (i->kind == n_struct ? t_struct : t_enum, d, 0));

        break;

    case n_impl:
        checkneeds (d);
        break;

    case n_type:
        if (i->impl)
        {
            checkimpl (d);

            if (self)
                membertype (d, self);
        }
        else if (!countof (i->generics))
            resolve (addnode (n_name, 0, N (i->node)->pos, i->name, 0, 0, 0),
                     &e);
        break;

    case n_const:
        if (i->impl)
        {
            checkimpl (d);

            if (self)
                constvalue (d, self);

            break;
        }

        valueof (d);
        break;

    case n_static:
        valueof (d);
        break;

    case n_trait:
        each (s, N (i->node)->d)
            needtrait (s, &e);
        break;

    case n_use:
        lookup (i->mod, i->name);
        break;

    case n_fn:
        if (i->impl)
            checkimpl (d);
        else if (countof (N (i->node)->c)
                 && N (itemof (N (i->node)->c, 0))->a == name_self)
            fail (pos_ (itemof (N (i->node)->c, 0)),
                  "only functions in an `impl` or a trait have `self`");

        if (!i->native && !isopen && !countof (N (i->node)->b))
            ensure (instof (d, self, self ? implargs (d, self) : 0), st_owned);
        break;
    }
}

void
forgetlib (void)
{
    for (inst_t i = 1; i < insts.n; i++)
        F (i)->istried = true;

    /* An error can have left the layout of a type in work.  */
    for (type_t t = 1; t < types.n; t++)
        if (T (t)->state == 1)
            T (t)->state = 0;

    for (int i = m_insts; i <= m_consts; i++)
        mapdrop (maps + i);

    /* There can be functions in them.  */
    for (decl_t d = 1; d < decls.n; d++)
        if (D (d)->kind == n_const || D (d)->kind == n_static)
            D (d)->state = 0;
}
