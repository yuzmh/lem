/* mod.c - Modules, and the declarations in them.

   Part of the Melo project, under the MIT License.
   SPDX-License-Identifier: MIT

   The folders of a program are its modules: `math::vec` is in math/vec.me next
   to the first file.  A module is read when a path goes through it, so what
   nobody names costs nothing.  */

#include "melo.h"
#include <stdlib.h>
#include <string.h>

__typeof__ (decls) decls;
__typeof__ (probes) probes;

/* Declarations by module and name, and the first modules of dependencies by
   name.  */

/* Modules.  */

static void collect (decl_t mod, list_t items);
static void collectone (decl_t mod, node_t n);
static void settle (void);
static void expanditems (uint32_t i);
static void loadall (decl_t d, const nums_t *late);

/* Calls of macros that make items.  They wait until all names are known.  */
struct making
{
    decl_t mod;
    node_t n;    /* The call, or an item for ATTR.  */
    node_t attr; /* A name in `derive`, or an attribute, or 0.  */
    uint32_t from;
    bool isderive;
};

/* What waits until all names are there: the heads of impls, and calls of macros
   for items.  */
static struct
{
    vec (struct making) heads, calls;
    uint32_t head, call; /* The next one of each.  */
    uint32_t walking;    /* How many uses are followed, or files read.  */
    bool isbusy;         /* Whether these are being done now.  */
} waiting;

/* The call of a macro whose items are added, or 0.  */
static uint32_t making;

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

/* Add what is in the file F to the module D.  */
static void
additems (decl_t d, uint32_t f)
{
    trap_t t;
    list_t items = 0;

    if (trapped (&t))
    {
        list_t attrs;

        decl_t root = rootof (d);

        /* All of a program is checked, so it is read at once.  */
        items = parse (f, &attrs, D (root)->isextern);
        checkattrs (attrs, 0);
        D (d)->feats = scoped (D (d)->feats, attrs);
    }

    untrap (&t);

    collect (d, items);
}

/* Read the file at PATH as the module D.  Return false if there is none.  */
static bool
readmodule (decl_t d, const char *path)
{
    push (&probes, path);

    uint32_t f = fileopen (path);

    if (f)
        additems (d, f);

    return f;
}

/* Return module NAME in the folder of MOD, or 0.  It is a file, or a folder
   whose own items are in a file beside it, or in `mod.me` inside.  */
static decl_t
findmodule (decl_t mod, sym_t name)
{
    struct info info;
    const char *folder = D (mod)->folder;

    if (!folder)
        return 0;

    char *inner = print ("%s/%s", folder, textof (name));
    char *path = print ("%s.me", inner), *within = print ("%s/mod.me", inner);
    bool isfile = lookat (path, &info) && info.isfile;
    bool isfolder = lookat (inner, &info) && info.isfolder;

    if (!isfile)
        push (&probes, path);

    if (!isfolder)
        push (&probes, inner);

    if (isfolder && exists (within))
    {
        if (isfile)
            die ("%s and %s are both the module `%s`", path, within,
                 textof (name));

        path = within;
        isfile = true;
    }
    else if (isfolder)
        push (&probes, within);
    else if (!isfile)
        return 0;

    decl_t d = adddecl (mod, 0, name);

    D (d)->folder = inner;
    D (d)->isfolder = isfolder;
    D (d)->feats = D (mod)->feats;
    *mapat (maps + m_items, paired (mod, name)) = d;

    if (isfile)
    {
        readmodule (d, path);
        settle ();
    }

    return d;
}

/* The functions of the compiler.  */
static decl_t nativemod;

decl_t coremod;
decl_t stdmod;
bool (*addstd) (sym_t name);
static decl_t *base; /* Which of them the program is, or NULL.  */
static sym_t basename_;

void
basehere (sym_t name)
{
    base = name == name_core ? &coremod : &stdmod;
    *base = 0;
    basename_ = name;
}

/* Return a new first module for the cask NAME in FOLDER.  */
static decl_t
newroot (sym_t name, const char *folder, feats_t feats)
{
    decl_t d = adddecl (0, 0, name);

    D (d)->folder = folder;
    D (d)->feats = feats;
    D (d)->feats.isquiet = true;
    D (d)->isextern = true;
    *mapat (maps + m_roots, name) = d;

    return d;
}

/* Read the cask whose first module is D.  Nothing in it needs who names it, so
   what waits there goes on waiting, and all in the cask is settled now.  */
static void
readroot (decl_t d, const nums_t *late)
{
    const char *path = print ("%s/lib.me", D (d)->folder);
    typeof (waiting) others = waiting;
    uint32_t from = making;

    memset (&waiting, 0, sizeof waiting);
    making = 0;

    waiting.walking++;

    if (!readmodule (d, path))
        die ("cannot read %s", path);

    loadall (d, late);
    waiting.walking--;
    settle ();

    vecdrop (&waiting.heads);
    vecdrop (&waiting.calls);
    waiting = others;
    making = from;
}

void
coreadd (const char *folder, feats_t feats, const nums_t *late)
{
    readroot (coremod = newroot (name_core, folder, feats), late);
}

void
stdadd (const char *folder, feats_t feats, const nums_t *late)
{
    readroot (stdmod = newroot (name_std, folder, feats), late);
}

void
rootadd (sym_t name, const char *folder, feats_t feats, const nums_t *late)
{
    readroot (newroot (name, folder, feats), late);
}

/* Return the function of the compiler called NAME, or 0.  */
static decl_t
nativeof (sym_t name)
{
    const char *text = textof (name);

    return text[0] == '_' && text[1] == '_' ? lookupin (nativemod, name) : 0;
}

void
nativeadd (feats_t feats)
{
#define onenative(name, attrs, text) attrs "pub const fn " text ";\n"
    static const char all[] = natives (onenative);
#undef onenative

    nativemod = newroot (symof (""), NULL, feats);

    decl_t first = decls.n;

    additems (nativemod, fileadd ("the compiler", all, sizeof all - 1));

    for (decl_t d = first; d < decls.n; d++)
        D (d)->native = (uint8_t)(d - first + 1);
}

decl_t
ambient (sym_t name, decl_t mod)
{
    decl_t native = nativeof (name);

    if (native)
        return native;

    decl_t d = lookup (coremod, name);

    return d || !stdmod || rootof (mod) == coremod ? d : lookup (stdmod, name);
}

/* Compare two names of files.  */
static int
comparenames (const void *a, const void *b)
{
    return strcmp (textof (*(const sym_t *)a), textof (*(const sym_t *)b));
}

/* Read all files in the folder of the module D: each is a part of the cask,
   whether something names it or not, but for those in LATE.  */
static void
loadall (decl_t d, const nums_t *late)
{
    folder_t *folder = D (d)->folder ? openfolder (D (d)->folder) : NULL;
    nums_t found = { 0 };

    if (!folder)
        return;

    for (const char *name; (name = nextfile (folder));)
    {
        const char *dot = strrchr (name, '.');
        size_t n = dot ? (size_t)(dot - name) : strlen (name);

        if (!n || (dot && strcmp (dot, ".me")))
            continue;

        /* These are the module of the folder itself.  */
        if (dot
            && (D (d)->mod ? !strncmp (name, "mod.", 4)
                           : !strncmp (name, "main.", 5)
                                 || !strncmp (name, "lib.", 4)))
            continue;

        push (&found, intern (name, n));
    }

    closefolder (folder);

    /* A folder has no order, and what is built must not depend on one.  */
    if (found.n)
        qsort (found.at, found.n, sizeof *found.at, comparenames);

    for (uint32_t i = 0; i < found.n; i++)
    {
        bool islate = false;

        for (uint32_t k = 0; late && k < late->n; k++)
            islate |= late->at[k] == found.at[i];

        if (islate)
            continue;

        decl_t m = mapget (maps + m_items, paired (d, found.at[i]));

        if (!m)
            m = findmodule (d, found.at[i]);

        if (m && D (m)->kind == n_mod && !D (m)->node)
            loadall (m, NULL);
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
    *mapat (maps + m_roots, symof (name)) = d;
}

decl_t
load (const char *path, const char *name, feats_t feats, bool isall)
{
    const char *slash = strrchr (path, '/');
    decl_t d = adddecl (0, 0, name ? symof (name) : 0);

    D (d)->folder = slash ? print ("%.*s", (int)(slash - path), path) : ".";
    D (d)->feats = feats;

    if (base && !*base)
        *base = *mapat (maps + m_roots, basename_) = d;

    waiting.walking++;

    if (!readmodule (d, path))
        die ("cannot read %s", path);

    if (isall)
        loadall (d, NULL);

    waiting.walking--;
    settle ();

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

uint64_t
pathhash (decl_t d)
{
    /* All threads that come here at once write the same.  */
    uint64_t h = __atomic_load_n (&D (d)->hash, __ATOMIC_RELAXED);

    if (!h)
    {
        const char *path = declpath (d);

        h = hashof (path, strlen (path), 1);
        __atomic_store_n (&D (d)->hash, h, __ATOMIC_RELAXED);
    }

    return h;
}

bool
sees (decl_t from, decl_t mod)
{
    while (from && from != mod)
        from = D (from)->mod;

    return from;
}

decl_t
rootof (decl_t mod)
{
    while (D (mod)->mod)
        mod = D (mod)->mod;

    return mod;
}

/* Return the name of the macro NAME: a trait can have the same one.  */
static sym_t
macroname (sym_t name)
{
    uint32_t *at = mapat (maps + m_macros, name);

    return *at ? *at : (*at = symof (print ("%s!", textof (name))));
}

decl_t
beginof (sym_t name, decl_t mod, uint32_t pos)
{
    decl_t first = rootof (mod), to = mapget (maps + m_roots, name);

    /* Another cask can have the name of a module of this one.  A file of tests
       has the name of what it tests, and only the folder gives them one.  */
    if (to && to != coremod && to != stdmod
        && (D (first)->isextern || !D (first)->name))
    {
        decl_t own = lookup (first, name);

        own = own ? own : findmodule (first, name);

        return own && D (own)->kind == n_mod ? own : to;
    }

    if (to)
        return to;

    /* The files in the folder of a module are its own names.  */
    if (D (mod)->isfolder)
    {
        to = mapget (maps + m_items, paired (mod, name));
        to = to ? to : findmodule (mod, name);

        if (to && D (to)->kind == n_mod)
            return to;
    }

    /* What the cask itself has comes before what is standard.  */
    if (!lookup (first, name) && !findmodule (first, name))
    {
        to = ambient (name, mod);

        if (to)
            return to;

        if (addstd && addstd (name))
            return mapget (maps + m_roots, name);
    }

    return member (first, name, mod, pos);
}

/* Return the declaration that the path N of a use leads to.  It begins in the
   first module of MOD, or with a dependency.  */
static decl_t
walk (node_t n, decl_t mod)
{
    const tree_t *x = N (n);

    if (x->c)
        return member (walk (x->c, mod), x->a, mod, x->pos);

    return beginof (x->a, mod, x->pos);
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

    /* A module that this leads to is only read here, and settled behind it.  */
    trap_t t;

    waiting.walking++;

    if (!trapped (&t))
    {
        /* It is reported once, and then means nothing.  */
        i = D (d);
        i->state = 2;
        i->target = 0;
        waiting.walking--;
        untrap (&t);
        leave ();
    }

    i->state = 1;
    i->target = walk (N (i->node)->a, i->mod);
    i->state = 2;
    untrap (&t);
    waiting.walking--;
    settle ();

    return i->target;
}

/* Return the macro NAME that MOD declares or uses, or 0.  */
static decl_t
macroin (decl_t mod, sym_t name)
{
    decl_t d = mapget (maps + m_items, paired (mod, macroname (name)));

    if (d)
        return d;

    d = mapget (maps + m_items, paired (mod, name));

    if (!d && D (mod)->isblock)
        return macroin (D (mod)->mod, name);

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

        if (!in && !N (x->c)->c)
            in = beginof (N (x->c)->a, mod, x->pos);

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

        if (!d && stdmod && rootof (mod) != coremod)
            d = macroin (stdmod, x->a);
    }

    mention (d, x->pos);

    return d;
}

decl_t
lookupin (decl_t mod, sym_t name)
{
    return follow (mapget (maps + m_items, paired (mod, name)));
}

decl_t
lookup (decl_t mod, sym_t name)
{
    decl_t d = lookupin (mod, name);

    return d || !D (mod)->isblock ? d : lookup (D (mod)->mod, name);
}

decl_t
blockof (node_t n, decl_t mod, sym_t name, feats_t feats, uint32_t from)
{
    uint32_t *at = mapat (maps + m_macros, n);

    if (*at)
        return *at;

    /* No program can write this name, and each block has its own.  */
    uint32_t count = 1;
    sym_t own;

    do
        own = symof (print ("%s{%u}", textof (name), count++));
    while (mapget (maps + m_items, paired (mod, own)));

    uint32_t before = making;

    making = from;

    decl_t d = adddecl (mod, 0, own);

    *at = d;
    *mapat (maps + m_items, paired (mod, own)) = d;
    D (d)->isblock = true;
    D (d)->feats = feats;

    each (x, N (n)->a)
        if (N (x)->kind >= n_fn)
            collectone (d, x);

    making = before;
    settle ();

    return d;
}

/* Return whether the macros that wait in the module D make the item NAME.  They
   are called now, one after another, until one does.  */
static bool
makesnow (decl_t d, sym_t name)
{
    for (uint32_t i = waiting.call; i < waiting.calls.n; i++)
    {
        if (waiting.calls.at[i].mod != d || !waiting.calls.at[i].n)
            continue;

        uint32_t before = making;
        trap_t t;

        if (trapped (&t))
            expanditems (i);

        untrap (&t);
        making = before;

        if (mapget (maps + m_items, paired (d, name)))
            return true;
    }

    return false;
}

decl_t
member (decl_t d, sym_t name, decl_t from, uint32_t pos)
{
    if (D (d)->kind != n_mod)
        fail (pos, "`%s` is not a module", declpath (d));

    decl_t raw = mapget (maps + m_items, paired (d, name)), to = follow (raw);

    if (!to)
        to = raw = findmodule (d, name);

    /* Only a macro has the name.  */
    if (!to)
        to = raw = macroin (d, name);

    if (!to && makesnow (d, name))
        return member (d, name, from, pos);

    if (!to)
        fail (pos, "there is no `%s`%s%s", textof (name),
              D (d)->name ? " in " : "", D (d)->name ? declpath (d) : "");

    if (!D (raw)->ispub && !sees (from, d))
        fail (pos, "`%s` is private", declpath (to));

    return to;
}

/* Declarations.  */

/* The types that derive something, which may be the trait of a copy.  */
static vec (struct making) copies;

/* Call a macro for the item N of MOD, or only the macro N.  */
static void
later (decl_t mod, node_t n, node_t attr, bool isderive)
{
    struct making c = { mod, n, attr, making, isderive };

    if (isderive)
        push (&copies, c);
    else
        push (&waiting.calls, c);
}

/* Set which types are copied, now that all names are known.  Macros can ask for
   that, so they come behind this.  */
static void
setcopies (void)
{
    static uint32_t next;

    for (; next < copies.n; next++)
    {
        struct making c = copies.at[next];
        env_t e = { .mod = c.mod };
        sym_t rest;
        trap_t t;
        decl_t trait = 0;

        if (trapped (&t) && N (c.attr)->kind == n_name)
            trait = pathof (c.attr, &e, &rest, NULL);

        untrap (&t);

        if (trait && trait == roleof (r_copy))
            D (mapget (maps + m_items, paired (c.mod, N (c.n)->a)))->iscopy
                = true;
        else
            push (&waiting.calls, c);
    }

    copies.n = next = 0;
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
    struct making c = waiting.calls.at[i];

    /* A `use` can have needed it before its turn.  */
    if (!c.n)
        return;

    waiting.calls.at[i].n = 0;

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

/* Do what waits: impls first, as macros can need them, and then one macro after
   another, each with what it made.  The order is that of the source.  */
static void
settle (void)
{
    if (waiting.isbusy || waiting.walking)
        return;

    for (waiting.isbusy = true;;)
    {
        trap_t t;

        if (waiting.head < waiting.heads.n)
        {
            struct making c = waiting.heads.at[waiting.head++];

            making = c.from;

            if (trapped (&t))
                addimpl (c.mod, c.n);

            untrap (&t);
            making = 0;
            continue;
        }

        setcopies ();

        if (waiting.call == waiting.calls.n)
            break;

        if (trapped (&t))
            expanditems (waiting.call);

        untrap (&t);
        making = 0;
        waiting.call++;
    }

    waiting.isbusy = false;
    waiting.heads.n = waiting.head = waiting.calls.n = waiting.call = 0;
}

void
makeitems (decl_t d, list_t args)
{
    uint32_t pos = posof (d);
    node_t path = addnode (n_name, 0, pos, D (d)->name, 0, 0, 0);

    later (D (d)->mod, addnode (n_macro, 0, pos, path, args, 0, 0), 0, false);
    settle ();
}

/* Check the attributes of the fields in LIST.  */
static void
checkmembers (list_t list)
{
    each (f, list)
        checkattrs (N (f)->c, f);
}

/* Add the name of the item N to MOD, or keep it for later.  */
static void
additem (decl_t mod, node_t n)
{
    tree_t *x = N (n);
    feats_t feats = D (mod)->feats;

    /* `quote { name!(...); }` is a block with a statement.  */
    if (x->kind == n_block && !x->b)
    {
        each (s, x->a)
            collectone (mod, s);

        return;
    }

    if (x->kind == n_macro)
    {
        later (mod, n, 0, false);
        return;
    }

    if (x->kind < n_fn)
        fail (x->pos, "an item is expected here");

    /* The first attribute that is a macro gets the item without it.  */
    node_t own = 0;

    each (a, x->attrs)
        if (!own && !isattr (N (a)->a))
            own = a;

    if (own)
    {
        uint32_t rest[countof (x->attrs)], count = 0;

        each (a, x->attrs)
            if (a != own)
                rest[count++] = a;

        x->attrs = listof (rest, count);
        later (mod, n, own, false);
        return;
    }

    checkattrs (x->attrs, n);

    if (x->kind == n_struct)
        checkmembers (x->c);

    if (x->kind == n_enum)
        each (v, x->c)
        {
            checkattrs (N (v)->d, v);
            checkmembers (N (v)->b);
        }

    if (x->kind == n_impl)
        push (&waiting.heads, (struct making){ mod, n, 0, making, false });
    else if (x->kind == n_extern)
    {
        feats = scoped (feats, x->attrs);

        each (f, x->a)
        {
            decl_t d = adddecl (mod, f, N (f)->a);
            bool isstatic = N (f)->kind == n_static;

            D (d)->isextern = true;

            if (isstatic && N (f)->op)
                fail (N (f)->pos, "a static of another language needs no "
                                  "`mut`, as it can always change");

            if (isstatic ? N (f)->c : N (f)->b || itemof (N (f)->d, 1))
                fail (N (f)->pos, isstatic
                                      ? "a static of another language has its "
                                        "value there"
                                      : "a function of another language has "
                                        "neither <> nor a body");

            checkattrs (N (f)->attrs, f);
            D (d)->feats = scoped (feats, N (f)->attrs);
            *mapat (maps + m_items, paired (mod, N (f)->a)) = d;
        }
    }
    else if (x->kind == n_mod && !x->a)
        collect (mod, x->b);
    else
    {
        sym_t name = x->kind == n_use ? x->b
                     : x->ismacro     ? macroname (x->a)
                                      : x->a;
        uint32_t *at = mapat (maps + m_items, paired (mod, name));

        if (*at)
            fail (x->pos, "there already is a `%s` here", textof (name));

        if (typeby (name))
            fail (x->pos, "`%s` is a native type", textof (name));

        if (nativemod != mod && nativeof (name))
            fail (x->pos, "`%s` is a function of the compiler", textof (name));

        if (x->kind == n_fn && x->op)
            fail (x->pos, "only a function in `extern \"C\"` has `...`");

        decl_t d = adddecl (mod, n, x->ismacro ? x->a : name);

        *at = d;

        D (d)->feats = scoped (feats, x->attrs);

        if (x->kind == n_fn || x->kind == n_struct || x->kind == n_enum
            || x->kind == n_type || x->kind == n_trait)
            D (d)->generics = x->b;

        if (D (d)->generics)
            needs (D (d)->feats, bit (i_generic), x->pos);

        if (x->kind == n_mod)
        {
            if (D (mod)->folder)
                D (d)->folder = print ("%s/%s", D (mod)->folder, textof (name));

            collect (d, x->b);
        }

        addroles (d);

        if (x->kind == n_struct || x->kind == n_enum)
        {
            each (a, x->attrs)
                if (N (a)->a == name_derive)
                    each (y, N (a)->b)
                        later (mod, n, y, true);

            each (m, x->c)
            {
                uint32_t *place = mapat (&D (d)->numbers, N (m)->a);

                if (*place)
                    fail (N (m)->pos, "there already is a `%s`",
                          textof (N (m)->a));

                *place = i_m + 1;
            }
        }
    }
}

/* Add the item N to MOD.  An error in it leaves the others.  */
static void
collectone (decl_t mod, node_t n)
{
    trap_t t;

    if (trapped (&t))
        additem (mod, n);

    untrap (&t);
}

/* Add the names of ITEMS to MOD.  What else they mean waits for `settle`.  */
static void
collect (decl_t mod, list_t items)
{
    each (n, items)
        collectone (mod, n);
}

void
loadlate (decl_t d)
{
    if (!D (d)->mod && D (d)->folder)
        loadall (d, NULL);

    settle ();
}

void
walkmods (struct store *w)
{
    walkone (w, &nativemod);
    walkone (w, &coremod);
    walkone (w, &stdmod);

    for (uint32_t i = 1; i < decls.n; i++)
    {
        declinfo_t *d = D (i);

        if (d->kind == n_mod)
            walktext (w, &d->folder);
        else if (d->kind == n_struct || d->kind == n_enum)
            walkmap (w, &d->numbers);
    }
}
