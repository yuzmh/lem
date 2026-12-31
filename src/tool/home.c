/* home.c - Where the standard casks are.

   Part of the LEM project, under the MIT License.
   SPDX-License-Identifier: MIT

   The compiler has no part of LEM in it.  `core`, `alloc` and what else is
   standard are casks, each in a folder:

   1. the one that `cask.lem` names, with `core = ...` under `[dep]`,
   2. `std/core` beside the compiler, or in `share/lem` of its installation,
   3. `~/.lemlang/VERSION/core`, for which LEM_HOME can name another folder.

   What is in none of them is read from the net, once for each version.  Every
   program has `core`, and the others when a path names them.  */

#include "tool/tool.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#ifndef LEM_STD
#define LEM_STD ""
#endif

/* Return the folder of the compiler.  */
static const char *
beside (void)
{
    char path[4096];
    ssize_t n = readlink ("/proc/self/exe", path, sizeof path - 1);

    if (n <= 0)
        return ".";

    path[n] = 0;
    *strrchr (path, '/') = 0;

    return print ("%s", path);
}

/* Return whether FOLDER has a cask.  */
static bool
iscask (const char *folder)
{
    return !access (print ("%s/cask.lem", folder), R_OK);
}

/* Read the standard casks from the address FROM to the new folder TO.  */
static void
getstd (const char *from, const char *home, const char *to)
{
    const char *new = print ("%s/%s.%d", home, LEM_VERSION, getpid ());
    struct depend d = { .name = "std", .from = from, .want = "v" LEM_VERSION };

    makefolder (home);
    removefolder (new);
    download (&d, d.want, new);

    /* The repository of the compiler has them in a folder.  */
    const char *inner = print ("%s/std", new);
    bool isinner = iscask (print ("%s/core", inner));

    if (!isinner && !iscask (print ("%s/core", new)))
    {
        removefolder (new);
        die ("there is no cask `core` in %s", from);
    }

    /* Another process may have been faster, which is as good.  */
    if (rename (isinner ? inner : new, to) && !iscask (print ("%s/core", to)))
        die ("cannot write %s", to);

    removefolder (new);
}

/* Return the folder with the standard casks.  */
static const char *
stdfolder (void)
{
    const char *from = getenv ("LEM_STD"), *own = getenv ("LEM_HOME");
    const char *home = getenv ("HOME");

    /* Who names an address wants what is there.  */
    if (!from || !*from)
    {
        static const char *const places[]
            = { "std", "../std", "../share/lem/std" };
        const char *folder = beside ();

        for (int i = 0; i < 3; i++)
        {
            const char *path = print ("%s/%s", folder, places[i]);

            if (iscask (print ("%s/core", path)))
                return stdplace = path;
        }

        from = LEM_STD;
    }

    if (!own && !home)
        die ("there is neither HOME nor LEM_HOME, so nothing says where `core` "
             "is");

    own = own ? own : print ("%s/.lemlang", home);

    const char *to = print ("%s/%s", own, LEM_VERSION);

    if (iscask (print ("%s/core", to)))
        return stdplace = to;

    if (!*from)
        die ("there is no `core` in %s; set LEM_STD to the address of a "
             "repository that has it",
             to);

    getstd (from, own, to);

    return stdplace = to;
}

/* Add the standard cask NAME, which something names.  */
static bool
addnamed (const char *name)
{
    static const char *const known[] = { "alloc" };

    if (oneof (name, known, sizeof known / sizeof *known) < 0)
        return false;

    const char *folder = print ("%s/%s", stdfolder (), name);

    rootadd (name, joined (folder, "src"), readcask (folder)->feats);

    return true;
}

/* Return whether P says where the standard cask NAME comes from, and set FOLDER
   to its place, or to NULL if there is to be none.  */
static bool
choose (const cask_t *p, const char *name, bool isnew, const char **folder)
{
    for (uint32_t i = 0; p && i < p->depends.n; i++)
    {
        const struct depend *d = p->depends.at + i;

        if (strcmp (d->name, name))
            continue;

        bool isnone = !d->want && !strcmp (d->from, "none");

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

    if (p && !strcmp (p->name, "core"))
    {
        basehere ("core");

        return;
    }

    if (options.isalone)
        return;

    if (!choose (p, "core", isnew, &folder))
        folder = print ("%s/core", stdfolder ());

    if (folder)
        coreadd (joined (folder, "src"), readcask (folder)->feats);
}

void
addstandard (const cask_t *p, bool isnew)
{
    const char *folder;

    if (options.isalone || !target.haslibc)
        return;

    if (p && !strcmp (p->name, "std"))
    {
        basehere ("std");

        return;
    }

    /* It needs what `core` has, so another one also chooses this.  */
    if (!choose (p, "std", isnew, &folder))
        folder = choose (p, "core", false, &folder)
                     ? NULL
                     : print ("%s/std", stdfolder ());

    if (folder)
        stdadd (joined (folder, "src"), readcask (folder)->feats);
}
