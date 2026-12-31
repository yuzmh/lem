/* call.c - Calls, and what makes structs.

   Part of the LEM project, under the MIT License.
   SPDX-License-Identifier: MIT.  */

#include "gen/gen.h"
#include <string.h>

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
    node_t n = g->node;
    type_t known = n ? knownof (n) : 0;

    want = known ? known : want;
    g->node = 0;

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

    val_t open;

    if (islater (&f, n, 0, pos, &open))
        return open;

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

    decl_t given = c.n > 1 ? implgiven (d, self, &g->env) : 0;

    if (given)
        return given;

    if (c.n > 1)
        fail (pos,
              "nothing tells which `%s` of `%s` this is, as with a type for "
              "the result",
              textof (D (d)->name), declpath (D (d)->trait));

    return c.f[0].d;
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

/* Return the bytes of V, a number, as a TO, which is another one of the same
   size or a larger integer.  */
static val_t
bitsof (val_t v, type_t to, uint32_t pos)
{
    const typeinfo_t *a = T (v.t), *b = T (to);
    bool isfloat = a->kind == t_float, ismade = b->kind == t_float;

    if (a->kind > t_float || a->kind < t_bool || b->kind > t_float
        || b->kind < t_int || a->bits > b->bits
        || (ismade && a->bits != b->bits))
        fail (pos, "`bits` is for two numbers of the same size");

    if (v.t == to)
        return v;

    type_t same = !isfloat || ismade ? to
                  : a->bits == 16    ? ty_u16
                  : a->bits == 32    ? ty_u32
                  : a->bits == 64    ? ty_u64
                                     : ty_u128;
    stmt_t s = { .kind = s_cast, .op = isfloat || ismade, .a = v.o };

    return castto (give (s, same, pos), to, pos);
}

/* Return the size of what the reference V leads to, or its alignment.  */
static val_t
extent (val_t v, bool issize, uint32_t pos)
{
    uint32_t p = deref (placeof (keep (v, pos)));
    const typeinfo_t *x = layout (placetype (p));

    if (x->kind == t_dyn)
        return tableword (p, issize ? 1 : 2, pos);

    uint32_t each_ = x->kind == t_str ? 1 : layout (x->of)->size;

    if (issize && isunsized (x->kind))
        return operate (o_mulw, lengthof (p, pos), number (ty_usize, each_),
                        ty_usize, pos);

    return number (ty_usize, issize             ? x->size
                             : x->kind == t_str ? 1
                                                : x->align);
}

/* Return the value of the native function D for its first type OF, with the
   values V.  These do what no function could.  */
static val_t
native (decl_t d, type_t of, type_t result, val_t *v, uint32_t pos)
{
    const char *name = textof (D (d)->name);
    type_t t = of ? baseof (of) : 0;

#define is(text) (!strcmp (name, text))
    needsunsafe (d, "calling", pos);

    if (is ("size_of"))
        return number (result, layout (of)->size);

    if (is ("align_of"))
        return number (result, layout (of)->align);

    if (is ("size_of_val") || is ("align_of_val"))
        return extent (v[0], *name == 's', pos);

    if (is ("plain"))
        return number (result, plainness (of));

    if (is ("bits"))
        return bitsof (coerce (v[0], baseof (v[0].t), pos), result, pos);

    if (is ("root"))
    {
        if (t != ty_f32 && t != ty_f64)
            fail (pos, "`root` is for f32 and f64");

        return give ((stmt_t){ .kind = s_un, .op = o_root, .a = v[0].o }, of,
                     pos);
    }

    if (is ("unset"))
    {
        if (T (t)->kind != t_array || T (T (t)->of)->kind != t_int)
            fail (pos, "`unset` is for an array of integers");

        stmt_t s = { .kind = s_fill, .op = 1, .a = number (T (t)->of, 0).o };

        return moved (give (s, of, pos));
    }

    if (is ("copy") || is ("compare"))
    {
        bool isread = is ("compare");
        stmt_t s = { .kind = isread ? s_compare : s_copy,
                     .a = v[0].o,
                     .b = v[1].o,
                     .list = operands (v + 2, 1) };

        if (isread)
            return give (s, result, pos);

        add (s, pos);

        return (val_t){ 0, ty_unit };
    }

    if (is ("slice_of") || is ("slice_mut"))
        return make (result, 0, v, 2, pos);

    /* A text is a slice of bytes, and only its type changes.  */
    if (is ("text_of"))
        return moved (castto (v[0], result, pos));

    if (is ("drop_at"))
    {
        if (T (of)->kind == t_slice)
            fail (pos, "this ends one value, and no slice");

        if (T (of)->kind == t_dyn)
            dropobject (v[0], pos);
        else if (layout (of)->isdrop)
            put (s_drop, pos)->place = deref (placeof (keep (v[0], pos)));

        return (val_t){ 0, ty_unit };
    }

    if (is ("tag"))
    {
        if (T (t)->kind != t_enum)
            fail (pos, "only an enum has a `tag`");

        return castto (readtagof (deref (placeof (keep (v[0], pos))), t, pos),
                       result, pos);
    }

#undef is
    fail (pos, "the compiler has no native function `%s`", name);
}

/* Call D with the trees ARGS.  OBJECT is the place before the dot, or 0.  */
val_t
call (decl_t d, type_t self, list_t explicit_, uint32_t object, list_t args,
      type_t want, uint32_t pos)
{
    node_t n = g->node;
    type_t known = n ? knownof (n) : 0;

    want = known ? known : want;
    g->node = 0;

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

    node_t result = itemof (x->d, 0);
    val_t open;

    if (!object && result && N (result)->kind != n_some
        && islater (&f, n, result, pos, &open))
        return open;

    list_t list = allknown (&f, pos);

    if (!self && D (d)->impl)
        self = envof (d, 0, list).self;

    /* In a trial, only the type of the result matters.  */
    each (a, list)
        if (!isclear (a))
        {
            env_t e = envof (d, self, list);
            type_t t = result ? resolve (result, &e) : ty_unit;

            return loadfrom (placeof (temp (t, pos)), pos);
        }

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

    if (D (d)->isnative)
    {
        env_t e = envof (d, 0, list);

        return native (d, countof (list) ? itemof (list, 0) : 0,
                       result ? resolve (result, &e) : ty_unit, v, pos);
    }

    return callinst (instof (d, self, list), v, count, pos);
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

            f = meantby (f, t, &g->env, x->pos);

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

    /* Each access to a register of a device counts.  */
    bool isdevice = !strcmp (text, "peek") || !strcmp (text, "poke");
    bool isget = (!strcmp (text, "read") || !strcmp (text, "peek")) && !count;
    bool isset = (!strcmp (text, "write") || !strcmp (text, "poke"))
                 && count == 1 && y->ismut;

    if (!isget && !isset)
        return false;

    needscap (bit (i_mem),
              isdevice ? "using the memory of a device"
              : isget  ? "reading through a pointer"
                       : "writing through a pointer",
              x->pos);

    if (isdevice
        && (!isscalar (y->of) || isfat (y->of)
            || T (baseof (y->of))->kind == t_ref))
        fail (x->pos, "`%s` is for numbers and pointers", text);

    uint32_t at
        = deref (isdevice ? placeof (keep (loadfrom (p, x->pos), x->pos)) : p);
    uint32_t dst = isget ? placeof (temp (y->of, x->pos)) : 0;
    val_t new = isget ? (val_t){ opnd (v_copy, at), y->of }
                      : exprto (itemof (x->c, 0), y->of);

    if (isdevice)
        add ((stmt_t){ .kind = s_atomic,
                       .op = isget ? at_peek : at_poke,
                       .dst = dst,
                       .place = at,
                       .a = isget ? 0 : new.o },
             x->pos);
    else
        storeto (isget ? dst : at, new, x->pos);

    *v = isget ? loadfrom (dst, x->pos) : (val_t){ 0, ty_unit };

    return true;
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
        type_t t = fixed (placetype (p));
        decl_t d = methodof (t, x->b);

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
