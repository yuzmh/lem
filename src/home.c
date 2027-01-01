/* home.c - Where the standard casks are.

   Part of the Melo project, under the MIT License.
   SPDX-License-Identifier: MIT

   The compiler has no part of Melo in it.  `core`, `alloc` and what else is
   standard are casks, each in a folder:

   1. the one that `cask.melo` names, with `core = ...` under `[dep]`,
   2. `std/core` beside the compiler, or in `share/melo` of its installation,
   3. `~/.melo/VERSION/core`, for which MELO_HOME can name another folder.

   What is in none of them is read from the net, once for each version.  Every
   program has `core`, and the others when a path names them.  */

#include "tool.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifndef MELO_STD
#define MELO_STD ""
#endif

/* Return whether FOLDER has a cask.  */
static bool
iscask (const char *folder)
{
    return exists (print ("%s/cask.melo", folder));
}

/* Read the standard casks from the address FROM to the new folder TO.  */
static void
getstd (const char *from, const char *home, const char *to)
{
    const char *new = print ("%s/%s.%ld", home, MELO_VERSION, processid ());
    struct depend d
        = { .name = name_std, .from = symof (from), .want = "v" MELO_VERSION };

    makefolder (home);
    removeall (new);
    download (&d, d.want, new);

    /* The repository of the compiler has them in a folder.  */
    const char *inner = print ("%s/std", new);
    bool isinner = iscask (print ("%s/core", inner));

    if (!isinner && !iscask (print ("%s/core", new)))
    {
        removeall (new);
        die ("there is no cask `core` in %s", from);
    }

    /* Another process may have been faster, which is as good.  */
    if (!movefile (isinner ? inner : new, to)
        && !iscask (print ("%s/core", to)))
        die ("cannot write %s", to);

    removeall (new);
}

const char *
stdfolder (void)
{
    const char *from = getenv ("MELO_STD"), *own = getenv ("MELO_HOME");
    const char *home = homefolder ();

    if (stdplace)
        return stdplace;

    /* Who names an address wants what is there.  */
    if (!from || !*from)
    {
        static const char *const places[]
            = { "std", "../std", "../share/melo/std" };
        for (size_t i = 0; i < countin (places); i++)
        {
            const char *path = print ("%s/%s", ownfolder (), places[i]);

            if (iscask (print ("%s/core", path)))
                return stdplace = path;
        }

        from = MELO_STD;
    }

    if (!own && !home)
        die (
            "there is neither HOME nor MELO_HOME, so nothing says where `core` "
            "is");

    own = own ? own : print ("%s/.melo", home);

    const char *to = print ("%s/%s", own, MELO_VERSION);

    if (iscask (print ("%s/core", to)))
        return stdplace = to;

    if (!*from)
        die ("there is no `core` in %s; set MELO_STD to the address of a "
             "repository that has it",
             to);

    getstd (from, own, to);

    return stdplace = to;
}

/* Add the standard cask NAME, which something names, if there is one.  */
static bool
addnamed (sym_t name)
{
    const char *folder = print ("%s/%s", stdfolder (), textof (name));

    if (!iscask (folder))
        return false;

    const cask_t *p = readcask (folder);

    rootadd (name, joined (folder, "src"), p->feats, &p->late);

    return true;
}

/* Return whether P says where the standard cask NAME comes from, and set FOLDER
   to its place, or to NULL if there is to be none.  */
static bool
choose (const cask_t *p, sym_t name, bool isnew, const char **folder)
{
    for (uint32_t i = 0; p && i < p->depends.n; i++)
    {
        const struct depend *d = p->depends.at + i;

        if (d->name != name)
            continue;

        bool isnone = !d->want && d->from == name_none;

        *folder = isnone ? NULL : folderof (d, p->folder, isnew);

        return true;
    }

    return false;
}

void
addcore (const cask_t *p, bool isnew)
{
    const char *folder;

    addstd = addnamed;

    if (p && p->name == name_core)
    {
        basehere (name_core);

        return;
    }

    if (options.isalone)
        return;

    if (!choose (p, name_core, isnew, &folder))
        folder = print ("%s/core", stdfolder ());

    if (!folder)
        return;

    p = readcask (folder);
    coreadd (joined (folder, "src"), p->feats, &p->late);
}

void
addstandard (const cask_t *p, bool isnew)
{
    const char *folder;

    if (options.isalone || !target.haslibc)
        return;

    if (p && p->name == name_std)
    {
        basehere (name_std);

        return;
    }

    /* It needs what `core` has, so another one also chooses this.  */
    if (!choose (p, name_std, isnew, &folder))
        folder = choose (p, name_core, false, &folder)
                     ? NULL
                     : print ("%s/std", stdfolder ());

    if (!folder)
        return;

    p = readcask (folder);
    stdadd (joined (folder, "src"), p->feats, &p->late);
}

/* Return whether P takes all standard casks from where they are, and nothing
   has to be shown of how they were checked.  */
static bool
isusual (const cask_t *p)
{
    for (uint32_t i = 0; p && i < p->depends.n; i++)
        if (iscask (
                print ("%s/%s", stdfolder (), textof (p->depends.at[i].name))))
            return false;

    if (options.proof || options.ischecks || args.ismir)
        return false;

    return !options.isalone && target.haslibc
           && !(p && iscask (print ("%s/%s", stdfolder (), textof (p->name))));
}

melokey_t
withlib (const cask_t *p, melokey_t stamp, melokey_t key)
{
    keytext (&stamp, stdfolder ());
    keynum (&stamp, isusual (p) ? libsum (key) : 0);

    return stamp;
}

const cask_t *
addstandards (const cask_t *p, melokey_t key)
{
    if (isusual (p))
    {
        uint32_t before = probes.n;

        addstd = addnamed;

        if (!readlib (key))
        {
            ismakinglib = true;
            addcore (p, false);
            addstandard (p, false);
            writelib (key, before);
            ismakinglib = false;
        }

        p = readagain (p);

        if (p)
            openlock ();

        return p;
    }

    if (p)
        openlock ();

    addcore (p, false);

    /* Only the tests of `core` use `std`.  */
    if (!p || p->name != name_core)
        addstandard (p, false);

    return p;
}
