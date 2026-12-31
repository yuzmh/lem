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
    env_t e = { i->mod, self, i->generics, args, i->feats, i->of };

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

int
nameat (list_t names, sym_t name)
{
    /* Those of a function hide those around it.  */
    for (uint32_t i = countof (names); i-- > 0;)
        if (N (itemof (names, i))->a == name)
            return (int)i;

    return -1;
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
    int own = x->kind == n_name && !x->c ? nameat (e->names, x->a) : -1;

    if (own >= 0)
    {
        type_t t = itemof (e->args, own);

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

list_t
boundargs (node_t b, decl_t trait, const env_t *e)
{
    const tree_t *x = N (b);
    list_t names = D (trait)->generics;
    uint32_t args[countof (x->b) + 1], n = 0;

    /* Those with a name say what a type of the trait has to be.  */
    each (a, x->b)
        if (N (a)->kind != n_init)
        {
            if (n < countof (names))
                args[n] = argument (a, itemof (names, n), e);

            n++;
        }

    if (n != countof (names))
        fail (x->pos, "`%s` needs %u argument%s in <>, and not %u",
              textof (x->a), countof (names), countof (names) == 1 ? "" : "s",
              n);

    return listof (args, n);
}

const char *
misfit (type_t t, node_t b, const env_t *e)
{
    const tree_t *x = N (b);
    sym_t rest;

    /* A function of this kind, or a loop over it gives this.  */
    if (x->kind == n_sign || isgenbound (b))
    {
        type_t as = resolve (b, e);
        bool good = x->kind == n_sign ? iscallable (t, as)
                                      : givenby (t) == T (as)->of;

        return good ? NULL
                    : print ("`%s` is no `%s`", typetext (t), typetext (as));
    }

    decl_t trait = pathof (b, e, &rest, NULL);

    if (!trait || rest || D (trait)->kind != n_trait)
        fail (x->pos, "this is not a trait");

    if (trait == roleof (r_copy))
        return layout (t)->iscopy
                   ? NULL
                   : print ("`%s` is not %s", typetext (t), declpath (trait));

    list_t args = boundargs (b, trait, e);

    if (!implements (t, trait, args))
        return print ("`%s` has no impl of the trait `%s`", typetext (t),
                      typetext (typedyn (trait, args)) + strlen ("dyn "));

    each (a, x->b)
    {
        const tree_t *y = N (a);

        if (y->kind != n_init)
            continue;

        decl_t d = memberin (t, y->a);
        type_t want = resolve (y->b, e);

        if (!d || D (d)->kind != n_type)
            fail (y->pos, "the trait `%s` has no type `%s`", declpath (trait),
                  textof (y->a));

        if (membertype (d, t) != want)
            return print ("the type `%s` of `%s` is `%s`, and not `%s`",
                          textof (y->a), typetext (t),
                          typetext (membertype (d, t)), typetext (want));
    }

    return NULL;
}

/* Fail at POS unless the types in the list WHERE fit their bounds.  */
static void
checkwhere (list_t where, const env_t *e, uint32_t pos)
{
    each (w, where)
    {
        type_t t = resolve (N (w)->a, e);

        each (b, N (w)->b)
        {
            const char *why = misfit (t, b, e);

            if (why)
                fail (pos, "%s", why);
        }
    }
}

void
checkargs (decl_t d, list_t args, uint32_t pos)
{
    const declinfo_t *i = D (d);
    env_t e = envof (d, 0, args);

    each (g, i->generics)
        each (b, N (g)->b)
        {
            const char *why = misfit (itemof (args, i_g), b, &e);

            if (why)
                fail (pos, "%s", why);
        }

    if (i->kind == n_fn)
        checkwhere (itemof (N (i->node)->d, 2), &e, pos);

    if (i->of && countof (N (i->impl)->d))
    {
        env_t outer = envof (i->of, e.self, args);

        checkwhere (N (i->impl)->d, &outer, pos);
    }
}

decl_t
implgiven (decl_t d, type_t t, const env_t *e)
{
    decl_t trait = D (d)->trait;

    each (g, e->names)
        each (b, e->args && itemof (e->args, i_g) == t ? N (g)->b : 0)
        {
            sym_t rest;

            if (N (b)->kind != n_name || pathof (b, e, &rest, NULL) != trait)
                continue;

            type_t as = typedyn (trait, boundargs (b, trait, e));

            for (decl_t o = d; o; o = D (o)->next)
                if (typedyn (trait, traitargs (o, t)) == as)
                    return o;
        }

    return 0;
}

decl_t
meantby (decl_t d, type_t t, const env_t *e, uint32_t pos)
{
    if (!D (d)->next)
        return d;

    for (decl_t o = d; e->of && o; o = D (o)->next)
        if (D (o)->of == e->of && t == e->self)
            return o;

    decl_t given = implgiven (d, t, e);

    if (given)
        return given;

    fail (pos,
          "`%s` has several impls of `%s`, and nothing tells which one "
          "this is",
          typetext (t), declpath (D (d)->trait));
}

type_t
membertype (decl_t d, type_t t)
{
    declinfo_t *i = D (d);
    env_t e = envof (d, t, implargs (d, t));

    if (i->state == 1)
        fail (N (i->node)->pos, "this type is made of itself");

    trap_t trap;

    if (!trapped (&trap))
    {
        i->state = 0;
        untrap (&trap);
        leave ();
    }

    i->state = 1;
    t = resolve (N (i->node)->c, &e);
    i->state = 0;
    untrap (&trap);

    return t;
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

        int own = e->args ? nameat (e->names, x->a) : -1;

        if (own >= 0)
            return itemof (e->args, own);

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
    node_t owner = 0;
    decl_t d = pathof (n, e, &rest, &owner);

    if (!d && !x->c && treekind (n))
        return ty_tree;

    if (rest)
    {
        type_t of = resolve (owner, e);
        decl_t own = memberin (of, rest);

        if (!own || D (own)->kind != n_type)
            fail (x->pos, "`%s` has no type `%s`", typetext (of), text);

        return membertype (meantby (own, of, e, x->pos), of);
    }

    if (!d)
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
    env_t inner = envof (d, 0, list);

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
        int own = y->kind == n_name && !y->c && e->args
                      ? nameat (e->names, y->a)
                      : -1;

        if (own >= 0)
            return typearray (t, T (itemof (e->args, own))->value);

        t = typearray (t, numberof (x->b, ty_usize, e));
        break;
    }

    case n_tuple:
    case n_sign:
    {
        uint32_t count = countof (x->a), parts[count + 1];

        for (uint32_t i = 0; i < count; i++)
        {
            parts[i] = resolve (itemof (x->a, i), e);

            if (isunsized (T (parts[i])->kind))
                fail (N (itemof (x->a, i))->pos, "a `%s` has no known size",
                      typetext (parts[i]));
        }

        list_t l = listof (parts, count);

        t = x->kind == n_tuple ? typetuple (l) : typefn (l);
        break;
    }

    case n_some:
        fail (x->pos, "`impl` is only for the result of a function");

    case n_dyn:
    {
        sym_t rest;

        if (N (x->a)->kind == n_sign)
        {
            t = typecall (resolve (x->a, e));
            break;
        }

        decl_t d = pathof (x->a, e, &rest, NULL);

        if (!d || rest || D (d)->kind != n_trait)
            fail (x->pos, "this is not a trait");

        t = typedyn (d, boundargs (x->a, d, e));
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
    env_t e = envof (d, t, T (t)->args);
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
    env_t e = envof (d, 0, 0);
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
