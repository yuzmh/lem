/* git.c - Casks from Git repositories, and the file cask.lock.

   Part of the Melo project, under the MIT License.
   SPDX-License-Identifier: MIT

   A line of cask.lock is `name address version commit`.  A commit is a hash
   of all files, so it says exactly what is built.  libgit2 is only loaded when
   a cask is not there yet.  */

#include "tool/tool.h"
#include <git2.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define lockpath "cask.lock"

struct lock
{
    sym_t name, from;
    const char *want, *commit;
    bool isused;
};

static vec (struct lock) locks;
static bool ischanged;

#define functions(x)                                                           \
    x (libgit2_init) x (clone) x (error_last) x (revparse_single)              \
        x (object_peel) x (object_id) x (oid_tostr) x (checkout_tree)          \
            x (checkout_options_init) x (object_free) x (repository_free)

static struct
{
    void *library;
#define x(name) __typeof__ (git_##name) *name;
    functions (x)
#undef x
} git;

void
openlock (void)
{
    size_t size;
    char *text = readall (lockpath, &size);

    push (&probes, lockpath);

    for (char *line = text ? strtok (text, "\n") : NULL; line;
         line = strtok (NULL, "\n"))
    {
        char *part[4], *rest = line;
        int n = 0;

        if (*line == '#')
            continue;

        while (n < 4 && rest)
        {
            char *space = strchr (rest, ' ');

            part[n++] = rest;

            if (space)
                *space++ = 0;

            rest = space;
        }

        if (n < 4 || rest || strlen (part[3]) != 40
            || strspn (part[3], "0123456789abcdef") != 40)
            die (lockpath " is damaged; `melo update` writes it again");

        push (&locks, (struct lock){ symof (part[0]), symof (part[1]), part[2],
                                     part[3], false });
    }
}

/* Compare two locks by their names.  */
static int
compare (const void *a, const void *b)
{
    return strcmp (textof (((const struct lock *)a)->name),
                   textof (((const struct lock *)b)->name));
}

void
closelock (bool isall)
{
    char *text = "# melo writes this file.\n";
    uint32_t n = 0;

    for (uint32_t i = 0; i < locks.n; i++)
        ischanged |= isall && !locks.at[i].isused;

    if (!ischanged)
        return;

    qsort (locks.at, locks.n, sizeof *locks.at, compare);

    for (uint32_t i = 0; i < locks.n; i++)
    {
        const struct lock *l = locks.at + i;

        if (isall && !l->isused)
            continue;

        text = print ("%s%s %s %s %s\n", text, textof (l->name),
                      textof (l->from), l->want, l->commit);
        n++;
    }

    if (!n)
        remove (lockpath);
    else if (!writeall (lockpath, text, strlen (text)))
        die ("cannot write " lockpath);
}

/* Load libgit2.  */
static void
start (void)
{
    if (git.library)
        return;

    git.library = openshared ("git2", NULL);

    for (int i = 9; !git.library && i > 5; i--)
        git.library = openshared ("git2", print ("1.%d", i));

    if (!git.library)
        die ("casks from Git need libgit2, which is not there");

#define x(name)                                                                \
    git.name = (__typeof__ (git.name))symbolof (git.library, "git_" #name);    \
    if (!git.name)                                                             \
        die ("libgit2 has no function git_" #name);
    functions (x)
#undef x

        git.libgit2_init ();
}

/* Fail with the error of libgit2.  */
static void
failed (const struct depend *d, const char *folder)
{
    const git_error *e = git.error_last ();

    removeall (folder);
    fail (d->pos, "cannot get `%s`: %s", textof (d->name),
          e ? e->message : "Git does not say why");
}

const char *
download (const struct depend *d, const char *want, const char *folder)
{
    git_repository *r = NULL;
    git_object *o = NULL, *commit = NULL;
    git_checkout_options how;
    char id[41];

    start ();
    git.checkout_options_init (&how, GIT_CHECKOUT_OPTIONS_VERSION);
    how.checkout_strategy = GIT_CHECKOUT_FORCE;

    if (!options.isquiet)
        fprintf (stderr, "getting %s %s from %s\n", textof (d->name), d->want,
                 textof (d->from));

    if (git.clone (&r, textof (d->from), folder, NULL))
        failed (d, folder);

    /* A branch of the other side is not one here.  */
    if (git.revparse_single (&o, r, print ("refs/remotes/origin/%s", want))
        && git.revparse_single (&o, r, want))
        failed (d, folder);

    if (git.object_peel (&commit, o, GIT_OBJECT_COMMIT)
        || git.checkout_tree (r, commit, &how))
        failed (d, folder);

    git.oid_tostr (id, sizeof id, git.object_id (commit));
    git.object_free (o);
    git.object_free (commit);
    git.repository_free (r);
    removeall (print ("%s/.git", folder));

    return print ("%s", id);
}

/* Return the folder for the commit of the cask NAME.  */
static const char *
placeof (sym_t name, const char *commit)
{
    return print (cachepath "/cask/%s-%.16s", textof (name), commit);
}

void
prunecasks (void)
{
    map_t kept = { 0 };

    for (uint32_t i = 0; i < locks.n; i++)
    {
        const char *name
            = strrchr (placeof (locks.at[i].name, locks.at[i].commit), '/') + 1;

        *mapat (&kept, hashof (name, strlen (name), 0)) = 1;
    }

    removeothers (cachepath "/cask", &kept);
    mapdrop (&kept);
}

const char *
fetch (const struct depend *d, bool isnew)
{
    struct lock *l = NULL;

    for (uint32_t i = 0; i < locks.n && !l; i++)
        if (locks.at[i].name == d->name && locks.at[i].from == d->from
            && !strcmp (locks.at[i].want, d->want))
            l = locks.at + i;

    if (l && (!isnew || l->isused))
    {
        const char *folder = placeof (d->name, l->commit);

        l->isused = true;

        if (exists (folder))
            return folder;
    }

    const char *new
        = print (cachepath "/cask/%s.%ld", textof (d->name), processid ());

    makefolder (cachepath "/cask");
    removeall (new);

    bool isknown = l && !isnew;
    const char *commit = download (d, isknown ? l->commit : d->want, new);
    const char *folder = placeof (d->name, commit);

    if (isknown && strcmp (commit, l->commit))
        fail (d->pos, "`%s` is not what " lockpath " says", textof (d->name));

    if (!movefile (new, folder))
        removeall (new);

    if (!l)
    {
        push (&locks,
              (struct lock){ d->name, d->from, d->want, commit, false });
        l = locks.at + locks.n - 1;
    }

    l->commit = commit;
    l->isused = true;
    ischanged |= !isknown;

    return folder;
}
