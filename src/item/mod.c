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
                           .attrs = n ? N (n)->attrs : 0 };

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

    vecdrop (&parts);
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
            sym_t name = x->kind == n_use ? x->b : x->a;
            uint32_t *at = mapat (&symbols, both (mod, name));

            if (*at)
                fail (x->pos, "there already is a `%s` here", textof (name));

            if (typeby (name))
                fail (x->pos, "`%s` is a native type", textof (name));

            decl_t d = *at = adddecl (mod, n, name);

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
