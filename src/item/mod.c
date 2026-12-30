/* mod.c - Modules, and the declarations in them.

   Part of the LEM project, under the MIT License.
   SPDX-License-Identifier: MIT

   The folders of a program are its modules: `math::vec` is in math/vec.em next
   to the first file.  A module is read when a path goes through it, so what
   nobody names costs nothing.  */

#include "item/part.h"
#include <dirent.h>
#include <string.h>
#include <sys/stat.h>

__typeof__ (decls) decls;
__typeof__ (probes) probes;
map_t symbols, methods, impls, roots;

/* Modules.  */

static void collect (decl_t mod, list_t items);

/* The call of a macro whose items are added, or 0.  */
static uint32_t making;

/* Return a new declaration in MOD for the tree N.  */
decl_t
adddecl (decl_t mod, node_t n, sym_t name)
{
    decl_t d = decls.n++;

    *D (d) = (declinfo_t){ .kind = n ? N (n)->kind : n_mod,
                           .ispub = n ? N (n)->ispub : true,
                           .name = name,
                           .node = n,
                           .mod = mod,
                           .attrs = n ? N (n)->attrs : 0,
                           .from = making };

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
        checkattrs (attrs, 0);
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

decl_t coremod;

void
corestart (void)
{
    static const char text[] = {
#embed "core.em"
        , 0
    };

    decl_t d = coremod = adddecl (0, 0, symof ("core"));
    list_t attrs;

    D (d)->isextern = true;
    D (d)->feats = (feats_t){ ~0u, 0, u_allow };
    *mapat (&roots, symof ("core")) = d;
    collect (d, parse (filetext ("core.em", text, sizeof text - 1), &attrs));
}

decl_t
coreof (const char *name)
{
    return mapget (&symbols, both (coremod, symof (name)));
}

void
rootadd (const char *name, const char *folder, feats_t feats)
{
    decl_t d = adddecl (0, 0, symof (name));

    D (d)->folder = folder;
    D (d)->feats = feats;
    D (d)->feats.unused = u_allow;
    D (d)->isextern = true;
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

    vecdrop (&found);
}

bool
isours (decl_t d)
{
    d = rootof (D (d)->kind == n_mod && !D (d)->mod ? d : D (d)->mod);

    return !D (d)->isextern;
}

void
rootname (const char *name, decl_t d)
{
    *mapat (&roots, symof (name)) = d;
}

decl_t
load (const char *path, const char *name, feats_t feats)
{
    const char *slash = strrchr (path, '/');
    decl_t d = adddecl (0, 0, name ? symof (name) : 0);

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
decl_t
rootof (decl_t mod)
{
    while (D (mod)->mod)
        mod = D (mod)->mod;

    return mod;
}

sym_t
macroname (sym_t name)
{
    static map_t known;
    uint32_t *at = mapat (&known, name);

    return *at ? *at : (*at = symof (print ("%s!", textof (name))));
}

/* Return the declaration that the path N of a use leads to.  It begins in the
   first module of MOD, or with a dependency.  */
static decl_t
walk (node_t n, decl_t mod)
{
    const tree_t *x = N (n);

    if (x->c)
        return member (walk (x->c, mod), x->a, mod, x->pos);

    decl_t to = mapget (&roots, x->a);

    return to ? to : member (rootof (mod), x->a, mod, x->pos);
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

    i->state = 1;

    decl_t to = walk (N (i->node)->a, i->mod);

    i->state = 2;

    return i->target = to;
}

/* Return the macro NAME that MOD declares or uses, or 0.  */
static decl_t
macroin (decl_t mod, sym_t name)
{
    decl_t d = mapget (&symbols, both (mod, macroname (name)));

    if (d)
        return d;

    d = mapget (&symbols, both (mod, name));

    if (!d || D (d)->kind != n_use || D (d)->state == 1)
        return 0;

    /* A trait and a macro can have the same name, and a use is for both.  */
    const tree_t *x = N (N (D (d)->node)->a);

    if (!x->c)
        return 0;

    uint8_t state = D (d)->state;

    D (d)->state = 1;

    decl_t to = walk (x->c, mod);

    to = D (to)->kind == n_mod ? macroin (to, x->a) : 0;
    D (d)->state = state;

    if (to && !D (to)->ispub && !sees (mod, D (to)->mod))
        fail (x->pos, "`%s` is private", declpath (to));

    if (to)
        D (d)->isnamed = true;

    return to;
}

decl_t
macroof (node_t n, decl_t from)
{
    const tree_t *x = N (n);

    if (x->kind != n_name)
        return 0;

    decl_t mod = x->mark ? D (expansions.at[x->mark].macro)->mod : from, d;

    if (x->c)
    {
        sym_t rest;
        env_t e = { .mod = from };
        decl_t in = pathof (x->c, &e, &rest, NULL);

        d = in && !rest && D (in)->kind == n_mod ? macroin (in, x->a) : 0;

        if (d && !D (d)->ispub && !sees (mod, D (d)->mod))
            fail (x->pos, "`%s` is private", declpath (d));
    }
    else
    {
        d = macroin (mod, x->a);
        d = d ? d : macroin (rootof (mod), x->a);

        if (!d && x->mark && expansions.at[x->mark].isitem)
            d = macroin (from, x->a);

        d = d ? d : macroin (coremod, x->a);
    }

    mention (d, x->pos);

    return d;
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

    /* Only a macro has the name.  */
    if (!to)
        to = raw = macroin (d, name);

    if (!to)
        fail (pos, "there is no `%s`%s%s", textof (name),
              D (d)->name ? " in " : "", D (d)->name ? declpath (d) : "");

    if (!D (raw)->ispub && !sees (from, d))
        fail (pos, "`%s` is private", declpath (to));

    return to;
}

/* Declarations.  */

/* Calls of macros that make items.  They wait until all names are known.  */
struct making
{
    decl_t mod;
    node_t n;    /* The call, or an item for ATTR.  */
    node_t attr; /* A name in `derive`, or an attribute, or 0.  */
    uint32_t from;
    bool isderive;
};

static vec (struct making) calls;

/* Call a macro for the item N of MOD, or only the macro N.  */
static void
later (decl_t mod, node_t n, node_t attr, bool isderive)
{
    push (&calls, (struct making){ mod, n, attr, making, isderive });
}

void
tellmacro (decl_t d)
{
    static map_t told;
    uint32_t from = D (d)->from;

    for (; from && !*mapat (&told, from); from = expansions.at[from].outer)
    {
        *mapat (&told, from) = 1;
        note (expansions.at[from].pos, "in what the macro `%s` made here",
              textof (D (expansions.at[from].macro)->name));
    }
}

/* Add what the call I of a macro makes.  */
static void
expanditems (uint32_t i)
{
    struct making c = calls.at[i];
    const tree_t *x = N (c.n);
    node_t path = x->a, attr = c.attr;
    list_t args = 0;
    uint32_t depth = 0;

    for (uint32_t k = c.from; k; k = expansions.at[k].outer)
        depth++;

    if (depth > 64)
        fail (x->pos, "macros make one another too deeply");

    if (attr)
    {
        if (!c.isderive && countof (N (attr)->b))
            fail (N (attr)->pos, "an attribute that is a macro has no "
                                 "arguments");

        args = listof (&c.n, 1);
        path = c.isderive
                   ? attr
                   : addnode (n_name, 0, N (attr)->pos, N (attr)->a, 0, 0, 0);
    }
    else
        args = x->b;

    decl_t d = macroof (path, c.mod);
    uint32_t pos = attr ? N (attr)->pos : x->pos;

    if (!d)
        fail (pos,
              c.isderive ? "there is no macro `%s` to derive this"
              : attr     ? "there is no attribute `%s`"
                         : "there is no macro `%s`",
              N (path)->kind == n_name ? textof (N (path)->a) : "");

    args = checkmacro (d, args, pos, attr ? 3 : 0, 4);

    inst_t fn = instof (d, 0, 0);
    uint32_t before = making, own = expansions.n;
    node_t made = expand (fn, args, pos,
                          N (path)->kind == n_name ? N (path)->mark : 0, true);

    making = own;
    expansions.at[making].outer = c.from;
    collect (c.mod, partsoftree (made));
    making = before;
}

static void collectnow (decl_t mod, list_t items);

/* Add the names of ITEMS to MOD, and what macros make of them.  */
static void
collect (decl_t mod, list_t items)
{
    static uint32_t depth, next;
    static bool isbusy;

    depth++;
    collectnow (mod, items);
    depth--;

    if (depth || isbusy)
        return;

    for (isbusy = true; next < calls.n; next++)
    {
        trap_t t;

        if (trapped (&t))
            expanditems (next);

        untrap (&t);
        making = 0;
    }

    isbusy = false;
    calls.n = next = 0;
}

/* Add the names of ITEMS to MOD, and then the functions of its impls.  */
static void
collectnow (decl_t mod, list_t items)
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

        tree_t *x = N (n);
        feats_t feats = D (mod)->feats;

        /* `quote { name!(...); }` is a block with a statement.  */
        if (x->kind == n_block && !x->b)
        {
            nums_t all = { 0 };

            each (s, x->a) push (&all, N (s)->kind == n_do ? N (s)->a : s);

            collectnow (mod, listof (all.at, all.n));
            vecdrop (&all);
            untrap (&t);
            continue;
        }

        if (x->kind == n_macro)
        {
            later (mod, n, 0, false);
            untrap (&t);
            continue;
        }

        if (x->kind < n_fn)
            fail (x->pos, "an item is expected here");

        /* The first attribute that is a macro gets the item without it.  */
        node_t own = 0;

        each (a, x->attrs) if (!own && !isattr (N (a)->a)) own = a;

        if (own)
        {
            nums_t all = { 0 };

            each (a, x->attrs) if (a != own) push (&all, a);

            x->attrs = listof (all.at, all.n);
            vecdrop (&all);
            later (mod, n, own, false);
            untrap (&t);
            continue;
        }

        checkattrs (x->attrs, n);

        if (x->kind == n_impl)
            push (&rest, n);
        else if (x->kind == n_extern)
            each (f, x->a)
            {
                decl_t d = adddecl (mod, f, N (f)->a);

                if (N (f)->b || itemof (N (f)->d, 1))
                    fail (N (f)->pos, "a function of another language has "
                                      "neither <> nor a body");

                checkattrs (N (f)->attrs, f);
                D (d)->isextern = true;
                D (d)->feats = scoped (feats, N (f)->attrs);
                *mapat (&symbols, both (mod, N (f)->a)) = d;
            }
        else if (x->kind == n_mod && !x->a)
            collect (mod, x->b);
        else
        {
            sym_t name = x->kind == n_use ? x->b
                         : x->ismacro     ? macroname (x->a)
                                          : x->a;
            uint32_t *at = mapat (&symbols, both (mod, name));

            if (*at)
                fail (x->pos, "there already is a `%s` here", textof (name));

            if (typeby (name))
                fail (x->pos, "`%s` is a native type", textof (name));

            if (x->kind == n_fn && x->op)
                fail (x->pos, "only a function in `extern \"C\"` has `...`");

            decl_t d = adddecl (mod, n, x->ismacro ? x->a : name);

            *at = d;

            D (d)->feats = scoped (feats, x->attrs);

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
                each (a, x->attrs) if (!strcmp (textof (N (a)->a), "derive"))
                    each (y,
                          N (a)->b) if (N (y)->kind != n_name
                                        || strcmp (textof (N (y)->a), "Copy"))
                        later (mod, n, y, true);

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

    vecdrop (&rest);
}
