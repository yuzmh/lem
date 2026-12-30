/* item.c - Modules, declarations, features and attributes.

   Part of the LEM project, under the MIT License.
   SPDX-License-Identifier: MIT

   The folders of a program are its modules: `math::vec` is in math/vec.em next
   to the first file.  A module is read when a path goes through it, so what
   nobody names costs nothing.  */

#include "lem.h"
#include <dirent.h>
#include <string.h>
#include <sys/stat.h>

__typeof__ (decls) decls;
__typeof__ (probes) probes;

/* Declarations by module and name, functions of impls by type and name, impls
   by trait and type, and the first modules of dependencies by name.  */
static map_t symbols, methods, impls, roots;

#define both(a, b) ((uint64_t)(a) << 32 | (b))

/* Features.  */

const char *const featnames[numfeatures] = {
#define x(name) #name,
    featurelist (x)
#undef x
};

uint32_t
featset (node_t a)
{
    uint32_t set = 0;

    each (x, N (a)->b)
    {
        const char *name
            = N (x)->kind == n_name && !N (x)->c ? textof (N (x)->a) : "";
        uint32_t one = !strcmp (name, "unsafe") ? f_unsafe : 0;

        for (int i = 0; i < numfeatures; i++)
            if (!strcmp (featnames[i], name))
                one = bit (i);

        if (!one)
            fail (N (x)->pos, "there is no feature with this name");

        set |= one;
    }

    return set;
}

/* Print the first feature in SET.  */
static const char *
firstof (uint32_t set)
{
    return featnames[__builtin_ctz (set)];
}

feats_t
scoped (feats_t f, list_t attrs)
{
    each (a, attrs)
    {
        const char *name = textof (N (a)->a);

        if (!strcmp (name, "enable"))
        {
            uint32_t set = featset (a);

#ifndef __x86_64__
            if (set & bit (i_f80))
                fail (N (a)->pos, "this processor has no f80");
#endif

            if (set & f.locked)
                fail (N (a)->pos, "`%s` is forbidden by a scope around this",
                      firstof (set & f.locked));

            f.on |= set;
        }
        else if (!strcmp (name, "disable"))
            f.on &= ~featset (a);
        else if (!strcmp (name, "forbid"))
        {
            uint32_t set = featset (a);

            f.on &= ~set;
            f.locked |= set;
        }
    }

    return f;
}

void
needs (feats_t f, uint32_t want, uint32_t pos)
{
    uint32_t left = want & ~f.on;

    if (left)
        fail (pos, "`%s` is %s here", firstof (left),
              left & f.locked ? "forbidden" : "not enabled");
}

/* Attributes.  */

node_t
attrof (list_t attrs, const char *name)
{
    each (a, attrs) if (!strcmp (textof (N (a)->a), name)) return a;

    return 0;
}

/* Fail if there is an attribute in ATTRS that nobody would read.  */
static void
checkattrs (list_t attrs)
{
    static const char *const known[]
        = { "align",  "cold",   "derive", "disable",  "enable",   "export",
            "forbid", "inline", "inv",    "no_alloc", "no_panic", "post",
            "pre",    "pure",   "repr",   "test",     "try",      "unsafe" };

    each (a, attrs)
    {
        bool good = false;

        for (size_t i = 0; i < sizeof known / sizeof *known; i++)
            good |= !strcmp (known[i], textof (N (a)->a));

        if (!good)
            fail (N (a)->pos, "there is no attribute `%s`", textof (N (a)->a));
    }
}

/* Modules.  */

static void collect (decl_t mod, list_t items);

/* Return a new declaration in MOD for the tree N.  */
static decl_t
adddecl (decl_t mod, node_t n, sym_t name)
{
    decl_t d = decls.n++;

    *D (d) = (declinfo_t){ .kind = n ? N (n)->kind : n_mod,
                           .ispub = n ? N (n)->ispub : true,
                           .name = name,
                           .node = n,
                           .mod = mod,
                           .attrs = n ? N (n)->extra : 0 };

    return d;
}

/* Read the file at PATH as the module D.  Return false if there is none.  */
static bool
readmodule (decl_t d, const char *path)
{
    push (&probes, path);

    uint32_t f = fileopen (path);

    if (!f)
        return false;

    trap_t t;
    list_t items = 0;

    if (trapped (&t))
    {
        list_t attrs;

        items = parse (f, &attrs);
        checkattrs (attrs);
        D (d)->feats = scoped (D (d)->feats, attrs);
        untrap (&t);
    }
    else
        untrap (&t);

    collect (d, items);

    return true;
}

/* Return module NAME in the folder of MOD, or 0.  */
static decl_t
findmodule (decl_t mod, sym_t name)
{
    struct stat info;
    const char *folder = D (mod)->folder;

    if (!folder)
        return 0;

    char *inner = print ("%s/%s", folder, textof (name));
    char *path = print ("%s.em", inner);
    bool isfile = !stat (path, &info) && S_ISREG (info.st_mode);

    if (!isfile)
    {
        push (&probes, path);

        if (stat (inner, &info) || !S_ISDIR (info.st_mode))
            return 0;
    }

    decl_t d = adddecl (mod, 0, name);

    D (d)->folder = inner;
    D (d)->feats = D (mod)->feats;
    *mapat (&symbols, both (mod, name)) = d;

    if (isfile)
        readmodule (d, path);

    return d;
}

void
rootadd (const char *name, const char *folder)
{
    decl_t d = adddecl (0, 0, symof (name));

    D (d)->folder = folder;
    D (d)->feats = (feats_t){ f_default, 0 };
    *mapat (&roots, symof (name)) = d;
    readmodule (d, print ("%s/lib.em", folder));
}

void
loadall (decl_t d)
{
    DIR *folder = D (d)->folder ? opendir (D (d)->folder) : NULL;
    nums_t found = { 0 };

    if (!folder)
        return;

    for (struct dirent *x; (x = readdir (folder));)
    {
        const char *dot = strrchr (x->d_name, '.');
        size_t n = dot ? (size_t)(dot - x->d_name) : strlen (x->d_name);

        if (!n || (dot && strcmp (dot, ".em")))
            continue;

        /* The first files are modules already.  */
        if (!D (d)->mod && dot
            && (!strncmp (x->d_name, "main.", 5)
                || !strncmp (x->d_name, "lib.", 4)))
            continue;

        push (&found, intern (x->d_name, n));
    }

    closedir (folder);

    for (uint32_t i = 0; i < found.n; i++)
    {
        decl_t m = mapget (&symbols, both (d, found.at[i]));

        if (!m)
            m = findmodule (d, found.at[i]);

        if (m && D (m)->kind == n_mod && !D (m)->node)
            loadall (m);
    }

    __builtin_free (found.at);
}

decl_t
load (const char *path, feats_t feats)
{
    const char *slash = strrchr (path, '/');
    decl_t d = adddecl (0, 0, 0);

    D (d)->folder = slash ? print ("%.*s", (int)(slash - path), path) : ".";
    D (d)->feats = feats;

    if (!readmodule (d, path))
        die ("cannot read %s", path);

    return d;
}

const char *
declpath (decl_t d)
{
    const declinfo_t *i = D (d);

    if (i->impl)
        return print ("%s::%s", typetext (envof (d, 0, 0).self),
                      textof (i->name));

    if (!i->mod || (!D (i->mod)->mod && !D (i->mod)->name))
        return textof (i->name);

    return print ("%s::%s", declpath (i->mod), textof (i->name));
}

bool
sees (decl_t from, decl_t mod)
{
    while (from && from != mod)
        from = D (from)->mod;

    return from;
}

/* Return the first module of the program or the dependency around MOD.  */
static decl_t
rootof (decl_t mod)
{
    while (D (mod)->mod)
        mod = D (mod)->mod;

    return mod;
}

/* Return what D stands for if it is a use.  */
static decl_t
follow (decl_t d)
{
    if (!d || D (d)->kind != n_use)
        return d;

    declinfo_t *i = D (d);

    if (i->state == 1)
        fail (N (i->node)->pos, "this use leads to itself");

    if (i->state == 2)
        return i->target;

    /* The path begins in the first module, or with a dependency.  */
    nums_t parts = { 0 };

    for (node_t n = N (i->node)->a; n; n = N (n)->c)
        push (&parts, n);

    node_t head = parts.at[parts.n - 1];
    decl_t root = rootof (i->mod), to = mapget (&roots, N (head)->a);

    i->state = 1;

    if (!to)
        to = member (root, N (head)->a, i->mod, N (head)->pos);

    for (uint32_t k = parts.n - 1; k-- > 0;)
        to = member (to, N (parts.at[k])->a, i->mod, N (parts.at[k])->pos);

    __builtin_free (parts.at);
    i->state = 2;

    return i->target = to;
}

decl_t
lookup (decl_t mod, sym_t name)
{
    return follow (mapget (&symbols, both (mod, name)));
}

decl_t
member (decl_t d, sym_t name, decl_t from, uint32_t pos)
{
    if (D (d)->kind != n_mod)
        fail (pos, "`%s` is not a module", declpath (d));

    decl_t raw = mapget (&symbols, both (d, name)), to = follow (raw);

    if (!to)
        to = raw = findmodule (d, name);

    if (!to)
        fail (pos, "there is no `%s`%s%s", textof (name),
              D (d)->name ? " in " : "", D (d)->name ? declpath (d) : "");

    if (!D (raw)->ispub && !sees (from, d))
        fail (pos, "`%s` is private", declpath (to));

    return to;
}

/* Impls.  */

/* Return the number that stands for all types like T, or for D.  */
static uint32_t
typekey (type_t t, decl_t d)
{
    if (t && T (t)->decl)
        d = T (t)->decl;

    return d ? d : t <= ty_last ? t | 1u << 31 : 0;
}

/* Add the functions of the impl N in MOD.  */
static void
addimpl (decl_t mod, node_t n)
{
    env_t e = { .mod = mod };
    node_t head = N (n)->a;
    uint32_t pos = N (n)->pos;
    decl_t d = 0, trait = 0;
    list_t generics = 0;
    sym_t rest = 0;
    type_t native = 0;
    bool isdrop = false;

    if (N (head)->kind == n_name)
    {
        native = N (head)->c ? 0 : typeby (N (head)->a);

        if (!native)
            d = pathof (head, &e, &rest, NULL);
    }

    if (rest
        || (!native
            && (!d
                || (D (d)->kind != n_struct && D (d)->kind != n_enum
                    && D (d)->kind != n_type))))
        fail (N (head)->pos, "only named types have functions");

    if (d)
    {
        /* The names in <> of the type get their meaning here.  */
        nums_t names = { 0 };
        list_t params = D (d)->generics;

        if (countof (params) != countof (N (head)->b))
            fail (N (head)->pos, "`%s` has %u parameters in <>",
                  textof (D (d)->name), countof (params));

        for (uint32_t i = 0; i < countof (params); i++)
        {
            const tree_t *x = N (itemof (N (head)->b, i));
            const tree_t *old = N (itemof (params, i));

            if (x->kind != n_name || x->b || x->c || typeby (x->a))
                fail (x->pos, "a new name for this parameter is expected");

            push (&names,
                  addnode (n_generic, 0, x->pos, x->a, old->b, old->c, 0));
        }

        generics = listof (names.at, names.n);
        __builtin_free (names.at);
    }

    if (N (n)->b)
    {
        isdrop = !N (N (n)->b)->c && !strcmp (textof (N (N (n)->b)->a), "Drop");

        if (!isdrop)
        {
            trait = pathof (N (n)->b, &e, &rest, NULL);

            if (!trait || rest || D (trait)->kind != n_trait)
                fail (N (N (n)->b)->pos, "this is not a trait");

            uint32_t *at = mapat (&impls, both (trait, typekey (native, d)));

            if (*at)
                fail (pos, "the type already has an impl of this trait");

            *at = n;

            if (D (trait)->mod != mod && (!d || D (d)->mod != mod))
                fail (pos, "an impl is in the module of the type or the trait");
        }
    }

    if (!trait && (d ? D (d)->mod != mod : D (rootof (mod))->name != 0))
        fail (pos, "this impl belongs into the module of the type");

    /* What the impl leaves out comes from the trait.  */
    nums_t all = { 0 };

    each (x, N (n)->c) push (&all, x);

    if (trait)
        each (x, N (D (trait)->node)->c)
        {
            bool has = false;

            each (y, N (n)->c) has |= N (y)->a == N (x)->a;

            if (!has && !itemof (N (x)->d, 1))
                fail (pos, "the function `%s` of the trait is missing",
                      textof (N (x)->a));

            if (!has)
                push (&all, x);
        }

    for (uint32_t i = 0; i < all.n; i++)
    {
        node_t x = all.at[i];
        bool isown = i < countof (N (n)->c);
        decl_t f = adddecl (isown ? mod : D (trait)->mod, x, N (x)->a);
        declinfo_t *info = D (f);
        uint32_t *at = mapat (&methods, both (typekey (native, d), N (x)->a));
        nums_t names = { 0 };

        checkattrs (info->attrs);

        if (*at)
            fail (N (x)->pos, "the type already has a function `%s`",
                  textof (N (x)->a));

        if (isdrop && strcmp (textof (N (x)->a), "drop"))
            fail (N (x)->pos, "Drop only has a function `drop`");

        *at = f;
        info->impl = n;
        info->ispub |= trait || isdrop;
        info->feats = scoped (D (info->mod)->feats, info->attrs);
        info->nimpl = countof (generics);

        each (g, generics) push (&names, g);

        each (g, N (x)->b) push (&names, g);

        info->generics = listof (names.at, names.n);
        __builtin_free (names.at);

        if (!itemof (N (x)->d, 1))
            fail (N (x)->pos, "this function has no body");
    }

    __builtin_free (all.at);
}

decl_t
methodof (type_t t, sym_t name)
{
    uint32_t key = typekey (t, 0);

    return key ? mapget (&methods, both (key, name)) : 0;
}

decl_t
dropof (type_t t)
{
    decl_t d = methodof (t, symof ("drop"));
    node_t trait = d ? N (D (d)->impl)->b : 0;

    return trait && !strcmp (textof (N (trait)->a), "Drop") ? d : 0;
}

bool
implements (type_t t, decl_t trait)
{
    uint32_t key = typekey (t, 0);

    return key && mapget (&impls, both (trait, key));
}

/* Declarations.  */

/* Add the names of ITEMS to MOD, and then the functions of its impls.  */
static void
collect (decl_t mod, list_t items)
{
    nums_t rest = { 0 };

    each (n, items)
    {
        trap_t t;

        if (!trapped (&t))
        {
            untrap (&t);
            continue;
        }

        const tree_t *x = N (n);
        feats_t feats = D (mod)->feats;

        checkattrs (x->extra);

        if (x->kind == n_impl)
            push (&rest, n);
        else if (x->kind == n_extern)
            each (f, x->a)
            {
                decl_t d = adddecl (mod, f, N (f)->a);

                if (N (f)->b || itemof (N (f)->d, 1))
                    fail (N (f)->pos, "a function of another language has "
                                      "neither <> nor a body");

                checkattrs (N (f)->extra);
                D (d)->isextern = true;
                D (d)->feats = scoped (feats, N (f)->extra);
                *mapat (&symbols, both (mod, N (f)->a)) = d;
            }
        else if (x->kind == n_mod && !x->a)
            collect (mod, x->b);
        else
        {
            sym_t name = x->kind == n_use ? x->b : x->a;
            uint32_t *at = mapat (&symbols, both (mod, name));

            if (*at)
                fail (x->pos, "there already is a `%s` here", textof (name));

            if (typeby (name))
                fail (x->pos, "`%s` is a native type", textof (name));

            decl_t d = *at = adddecl (mod, n, name);

            D (d)->feats = scoped (feats, x->extra);

            if (x->kind == n_fn || x->kind == n_struct || x->kind == n_enum
                || x->kind == n_type)
                D (d)->generics = x->b;

            if (D (d)->generics)
                needs (D (d)->feats, bit (i_generic), x->pos);

            if (x->kind == n_mod)
            {
                if (D (mod)->folder)
                    D (d)->folder
                        = print ("%s/%s", D (mod)->folder, textof (name));

                collect (d, x->b);
            }

            if (x->kind == n_struct || x->kind == n_enum)
                each (m, x->c)
                {
                    uint32_t *place = mapat (&D (d)->numbers, N (m)->a);

                    if (*place)
                        fail (N (m)->pos, "there already is a `%s`",
                              textof (N (m)->a));

                    *place = i_m + 1;
                }
        }

        untrap (&t);
    }

    for (uint32_t i = 0; i < rest.n; i++)
    {
        trap_t t;

        if (trapped (&t))
            addimpl (mod, rest.at[i]);

        untrap (&t);
    }

    __builtin_free (rest.at);
}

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
        type_t native = head->c ? 0 : typeby (head->a);
        env_t outer = { .mod = i->mod, .feats = i->feats };
        sym_t rest;

        if (native)
            e.self = native;
        else
        {
            decl_t to = pathof (N (i->impl)->a, &outer, &rest, NULL);
            list_t own = args ? listof (&itemof (args, 0), i->nimpl) : 0;

            e.self = D (to)->kind == n_type && args
                         ? resolve (N (i->impl)->a, &e)
                         : typenamed (D (to)->kind == n_struct ? t_struct
                                      : D (to)->kind == n_enum ? t_enum
                                                               : t_refine,
                                      to, own);
        }
    }

    return e;
}

decl_t
pathof (node_t n, const env_t *e, sym_t *rest, node_t *owner)
{
    const tree_t *x = N (n);
    /* A name that a macro wrote means what it does where the macro is.  */
    decl_t mod = x->extra ? D (expansions.at[x->extra].macro)->mod : e->mod;

    *rest = 0;

    if (!x->c)
    {
        decl_t d = lookup (mod, x->a);

        return d ? d : lookup (rootof (mod), x->a);
    }

    sym_t inner;
    const tree_t *before = N (x->c);
    decl_t d = pathof (x->c, e, &inner, owner);

    if (inner)
        fail (x->pos, "there is nothing in `%s`", textof (inner));

    if (!d && !before->c)
    {
        d = mapget (&roots, before->a);

        /* Names in <>, Self and native types are for the caller.  */
        bool isname
            = typeby (before->a) || !strcmp (textof (before->a), "Self");

        each (g, e->names) isname |= N (g)->a == before->a;

        if (!d && !isname)
            d = member (rootof (mod), before->a, mod, before->pos);
    }

    if (d && D (d)->kind == n_mod)
        return member (d, x->a, mod, x->pos);

    *rest = x->a;

    if (owner)
        *owner = x->c;

    return d;
}

/* Types of trees.  */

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
        each (y, e->names) if (N (y)->a == x->a)
        {
            type_t t = itemof (e->args, i_y);

            if (T (t)->kind != t_value)
                fail (x->pos, "a number is expected");

            return t;
        }

    type_t of = resolve (N (g)->c, e);

    return typevalue (numberof (n, of, e), of);
}

void
checkargs (decl_t d, list_t args, uint32_t pos)
{
    env_t e = envof (d, 0, args);

    each (g, D (d)->generics) each (b, N (g)->b)
    {
        type_t t = itemof (args, i_g);
        sym_t rest;
        decl_t trait = pathof (b, &e, &rest, NULL);

        if (!strcmp (textof (N (b)->a), "Copy") && !trait)
        {
            if (!layout (t)->iscopy)
                fail (pos, "`%s` is not Copy", typetext (t));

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

        each (g, e->names) if (N (g)->a == x->a
                               && e->args) return itemof (e->args, i_g);

        if (native)
            return native;

        if (!strcmp (text, "Self") && e->self)
            return e->self;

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
            each (g, e->names) if (N (g)->a == y->a
                                   && e->args) return typearray (t,
                                                                 T (itemof (
                                                                        e->args,
                                                                        i_g))
                                                                     ->value);

        t = typearray (t, numberof (x->b, ty_usize, e));
        break;
    }

    case n_tuple:
    {
        uint32_t count = countof (x->a), parts[count + 1];

        for (uint32_t i = 0; i < count; i++)
            parts[i] = resolve (itemof (x->a, i), e);

        t = typetuple (listof (parts, count));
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
        if (T (parts[i])->kind == t_slice || T (parts[i])->kind == t_str)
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

        numbers[i] = next++;
    }

    return listof (numbers, n);
}
