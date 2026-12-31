/* path.c - What paths and types mean.

   Part of the LEM project, under the MIT License.
   SPDX-License-Identifier: MIT.  */

#include "item/part.h"
#include <string.h>

int
memberof (decl_t d, sym_t name)
{
    return (int)mapget (&D (d)->numbers, name) - 1;
}

env_t
envof (decl_t d, type_t self, list_t args)
{
    declinfo_t *i = D (d);
    env_t e = { i->mod, self, i->generics, args, i->feats };

    if (!self && i->impl)
    {
        /* Without arguments, the names stand for themselves in errors.  */
        const tree_t *head = N (N (i->impl)->a);
        type_t native = head->kind != n_name || head->c ? 0 : typeby (head->a);
        env_t outer = { .mod = i->home, .feats = i->feats };
        env_t inner = e;
        sym_t rest;

        inner.mod = i->home;

        if (head->kind == n_repeat)
            e.self = args ? typearray (itemof (args, 0),
                                       T (itemof (args, 1))->value)
                          : 0;
        else if (head->kind == n_slice)
            e.self = args ? typeslice (itemof (args, 0)) : 0;
        else if (head->kind == n_tuple)
            e.self
                = args ? typetuple (listof (&itemof (args, 0), i->nimpl)) : 0;
        else if (native)
            e.self = native;
        else
        {
            decl_t to = pathof (N (i->impl)->a, &outer, &rest, NULL);
            list_t own = args ? listof (&itemof (args, 0), i->nimpl) : 0;

            e.self = D (to)->kind == n_type && args
                         ? resolve (N (i->impl)->a, &inner)
                         : typenamed (D (to)->kind == n_struct ? t_struct
                                      : D (to)->kind == n_enum ? t_enum
                                                               : t_refine,
                                      to, own);
        }
    }

    return e;
}

/* The same as `pathof`, but a static that the program replaced is itself.  */
static decl_t
findpath (node_t n, const env_t *e, sym_t *rest, node_t *owner)
{
    const tree_t *x = N (n);
    /* A name that a macro wrote means what it does where the macro is.  */
    decl_t mod = x->mark ? D (expansions.at[x->mark].macro)->mod : e->mod;

    *rest = 0;

    if (!x->c)
    {
        decl_t d = 0;

        /* One in a block that came with it is nearer.  */
        for (decl_t m = e->mod; x->mark && !d && D (m)->isblock; m = D (m)->mod)
            if (D (m)->from == x->mark)
                d = lookupin (m, x->a);

        if (!d)
            d = lookup (mod, x->a);

        if (!d)
            d = lookup (rootof (mod), x->a);

        /* An item that a macro made can name what came with it.  */
        if (!d && x->mark && expansions.at[x->mark].isitem)
            d = lookup (e->mod, x->a);

        /* The names of the standard casks need no `use`, and all others come
         * first.  */
        if (!d)
            return ambient (x->a, mod);

        mention (d, x->pos);

        return d;
    }

    sym_t inner;
    const tree_t *before = N (x->c);

    /* A type that is no name, which a macro put here.  */
    if (before->kind != n_name)
    {
        *rest = x->a;

        if (owner)
            *owner = x->c;

        return 0;
    }

    decl_t d = findpath (x->c, e, &inner, owner);

    if (inner)
        fail (x->pos, "there is nothing in `%s`", textof (inner));

    if (!d && !before->c)
    {
        /* Names in <>, Self and native types are for the caller.  */
        bool isname = typeby (before->a) || !strcmp (textof (before->a), "Self")
                      || !strcmp (textof (before->a), "atomic");

        each (g, e->names)
            isname |= N (g)->a == before->a;

        if (!isname)
            d = beginof (before->a, mod, before->pos);
    }

    if (d && D (d)->kind == n_mod)
    {
        d = member (d, x->a, mod, x->pos);
        mention (d, x->pos);

        return d;
    }

    *rest = x->a;

    if (owner)
        *owner = x->c;

    return d;
}

decl_t
pathof (node_t n, const env_t *e, sym_t *rest, node_t *owner)
{
    return currentof (findpath (n, e, rest, owner));
}

/* Types of trees.  */

int
treekind (node_t n)
{
    static const char *const names[] = { "Expr", "Type", "Item", "Items" };

    if (n && isident (n))
        for (int i = 0; i < 4; i++)
            if (!strcmp (textof (N (n)->a), names[i]))
                return i + 1;

    return 0;
}

/* Return the argument N for the parameter G in <>.  */
static type_t
argument (node_t n, node_t g, const env_t *e)
{
    const tree_t *x = N (n);

    if (!N (g)->c)
    {
        type_t t = resolve (n, e);

        if (T (t)->kind == t_value)
            fail (x->pos, "a type is expected");

        return t;
    }

    /* A name may be that of a parameter around this.  */
    if (x->kind == n_name && !x->c)
        each (y, e->names)
            if (N (y)->a == x->a)
            {
                type_t t = itemof (e->args, i_y);

                if (T (t)->kind != t_value)
                    fail (x->pos, "a number is expected");

                return t;
            }

    type_t of = resolve (N (g)->c, e);

    return typevalue (numberof (n, of, e), of);
}

bool
isgenbound (node_t b)
{
    const tree_t *x = N (b);

    return x->kind == n_name && !x->c && !strcmp (textof (x->a), "gen")
           && countof (x->b) == 1;
}

void
checkargs (decl_t d, list_t args, uint32_t pos)
{
    env_t e = envof (d, 0, args);

    each (g, D (d)->generics)
        each (b, N (g)->b)
        {
            type_t t = itemof (args, i_g);
            sym_t rest;

            /* A function of this kind.  */
            if (N (b)->kind == n_sign)
            {
                type_t as = resolve (b, &e);

                if (!iscallable (t, as))
                    fail (pos, "`%s` is no `%s`", typetext (t), typetext (as));

                continue;
            }

            /* A loop over it gives this.  */
            if (isgenbound (b))
            {
                type_t as = resolve (b, &e);

                if (givenby (t) != T (as)->of)
                    fail (pos, "`%s` is no `%s`", typetext (t), typetext (as));

                continue;
            }

            decl_t trait = pathof (b, &e, &rest, NULL);

            if (trait && !rest && trait == roleof (r_copy))
            {
                if (!layout (t)->iscopy)
                    fail (pos, "`%s` is not %s", typetext (t),
                          declpath (trait));

                continue;
            }

            if (!trait || rest || D (trait)->kind != n_trait)
                fail (N (b)->pos, "this is not a trait");

            if (!implements (t, trait))
                fail (pos, "`%s` has no impl of the trait `%s`", typetext (t),
                      declpath (trait));
        }
}

/* Return the type of the path N.  */
static type_t
resolvepath (node_t n, const env_t *e)
{
    const tree_t *x = N (n);
    const char *text = textof (x->a);

    if (!x->c)
    {
        type_t native = typeby (x->a);

        each (g, e->names)
            if (N (g)->a == x->a && e->args)
                return itemof (e->args, i_g);

        if (native)
            return native;

        if (!strcmp (text, "Self") && e->self)
            return e->self;

        if (!strcmp (text, "atomic"))
        {
            if (countof (x->b) != 1)
                fail (x->pos, "`atomic` needs a type in <>");

            return typeatomic (resolve (itemof (x->b, 0), e), x->pos);
        }

        if (!strcmp (text, "gen") && countof (x->b) == 1
            && !lookup (e->mod, x->a))
            return typegen (resolve (itemof (x->b, 0), e), 0, NULL);

        if (!strcmp (text, "range"))
        {
            if (countof (x->b) != 1)
                fail (x->pos, "`range` needs a type of integers in <>");

            type_t of = resolve (itemof (x->b, 0), e);

            if (T (of)->kind != t_int)
                fail (x->pos, "a range has integers");

            return typerange (of);
        }
    }

    sym_t rest;
    decl_t d = pathof (n, e, &rest, NULL);

    if (!d && !x->c && treekind (n))
        return ty_tree;

    if (!d || rest)
        fail (x->pos, "there is no type `%s`", text);

    declinfo_t *i = D (d);

    if (i->kind != n_struct && i->kind != n_enum && i->kind != n_type)
        fail (x->pos, "`%s` is not a type", text);

    uint32_t count = countof (i->generics), args[count + 1];

    if (countof (x->b) != count)
        fail (x->pos, "`%s` needs %u arguments in <>, and not %u", text, count,
              countof (x->b));

    for (uint32_t k = 0; k < count; k++)
        args[k] = argument (itemof (x->b, k), itemof (i->generics, k), e);

    list_t list = listof (args, count);

    if (countof (i->generics))
        checkargs (d, list, x->pos);

    if (i->kind != n_type)
        return typenamed (i->kind == n_struct ? t_struct : t_enum, d, list);

    /* Another name, or a refinement.  */
    env_t inner = { i->mod, 0, i->generics, list, i->feats };

    if (i->state == 1)
        fail (N (i->node)->pos, "this type is made of itself");

    i->state = 1;

    type_t of = resolve (N (i->node)->c, &inner);

    i->state = 0;

    if (!N (i->node)->d)
        return of;

    if (T (baseof (of))->kind > t_float)
        fail (N (i->node)->pos, "only numbers and bool can be refined");

    type_t t = typenamed (t_refine, d, list);

    T (t)->of = of;

    return t;
}

type_t
resolve (node_t n, const env_t *e)
{
    const tree_t *x = N (n);
    type_t t;

    switch (x->kind)
    {
    case n_name:
        t = resolvepath (n, e);
        break;

    case n_ref:
        t = typeref (resolve (x->a, e), x->op);
        break;

    case n_ptr:
        t = typeptr (resolve (x->a, e), x->op);
        break;

    case n_slice:
        t = typeslice (resolve (x->a, e));
        break;

    case n_repeat:
    {
        const tree_t *y = N (x->b);

        t = resolve (x->a, e);

        /* A name in <> already is a number.  */
        if (y->kind == n_name && !y->c)
            each (g, e->names)
                if (N (g)->a == y->a && e->args)
                    return typearray (t, T (itemof (e->args, i_g))->value);

        t = typearray (t, numberof (x->b, ty_usize, e));
        break;
    }

    case n_tuple:
    case n_sign:
    {
        uint32_t count = countof (x->a), parts[count + 1];

        for (uint32_t i = 0; i < count; i++)
            parts[i] = resolve (itemof (x->a, i), e);

        list_t l = listof (parts, count);

        t = x->kind == n_tuple ? typetuple (l) : typefn (l);
        break;
    }

    case n_dyn:
    {
        sym_t rest;
        decl_t d = pathof (x->a, e, &rest, NULL);

        if (!d || rest || D (d)->kind != n_trait)
            fail (x->pos, "this is not a trait");

        t = typedyn (d);
        break;
    }

    default:
        fail (x->pos, "a type is expected");
    }

    needs (e->feats, T (t)->feats, x->pos);

    return t;
}

list_t
partsof (type_t t)
{
    decl_t d = T (t)->decl;
    const tree_t *x = N (D (d)->node);
    env_t e = { D (d)->mod, t, D (d)->generics, T (t)->args, D (d)->feats };
    uint32_t n = countof (x->c), parts[n + 1];

    for (uint32_t i = 0; i < n; i++)
    {
        const tree_t *m = N (itemof (x->c, i));

        if (m->kind == n_member)
        {
            parts[i] = resolve (m->b, &e);
            continue;
        }

        uint32_t count = countof (m->b), inner[count + 1];

        for (uint32_t k = 0; k < count; k++)
            inner[k] = resolve (N (itemof (m->b, k))->b, &e);

        parts[i] = typetuple (listof (inner, count));
    }

    for (uint32_t i = 0; i < n; i++)
        if (isunsized (T (parts[i])->kind))
            fail (N (itemof (x->c, i))->pos, "a field needs a known size");

    return listof (parts, n);
}

list_t
numbersof (type_t t)
{
    decl_t d = T (t)->decl;
    const tree_t *x = N (D (d)->node);
    env_t e = { D (d)->mod, 0, 0, 0, D (d)->feats };
    uint32_t n = countof (x->c), numbers[n + 1], next = 0;

    for (uint32_t i = 0; i < n; i++)
    {
        const tree_t *v = N (itemof (x->c, i));

        if (v->c)
            next = numberof (v->c, ty_u32, &e);

        for (uint32_t k = 0; k < i; k++)
            if (numbers[k] == next)
                fail (v->pos, "two variants have the number %u", next);

        node_t repr = attrof (D (d)->attrs, "repr");

        if (repr && (wide_t)next > typemax (tagof (t)))
            fail (v->pos, "the number %u does not fit into a `%s`", next,
                  typetext (tagof (t)));

        numbers[i] = next++;
    }

    return listof (numbers, n);
}

/* Names for debuggers.  */

uint32_t
posof (decl_t d)
{
    return d && D (d)->node ? N (D (d)->node)->pos : 0;
}

const char *
partname (type_t t, int v, uint32_t i)
{
    const typeinfo_t *x = T (t);

    if (x->kind == t_range)
        return i ? "end" : "start";

    if (x->kind == t_gen)
    {
        /* The variables of its body.  */
        const struct maker *m = gens.at + x->value;
        const mir_t *body = F (m->body)->mir;

        for (uint32_t l = 1; i && l < m->nlocals; l++)
            if (m->fields[l] == i && body->locals.at[l].name)
                return textof (body->locals.at[l].name);

        return i ? print ("part%u", i) : "state";
    }

    if (x->kind != t_struct && x->kind != t_enum)
        return print ("%u", i);

    node_t n = itemof (N (D (x->decl)->node)->c, v < 0 ? i : (uint32_t)v);

    if (v >= 0)
        n = itemof (N (n)->b, i);

    const char *name = textof (N (n)->a);

    /* As debuggers know tuples.  */
    return *name >= '0' && *name <= '9' ? print ("__%s", name) : name;
}

const char *
lastname (const char *name)
{
    const char *last = name;

    for (const char *c = name; *c && *c != '<' && *c != '('; c++)
        if (c[0] == ':' && c[1] == ':')
            last = c + 2;

    return last;
}
