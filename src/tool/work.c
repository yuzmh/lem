/* work.c - Workspaces, and the casks that others need.

   Part of the Melo project, under the MIT License.
   SPDX-License-Identifier: MIT

   A workspace is a cask.melo with a section [work], which lists the folders of
   its casks.  They share its settings, one cask.lock, one cache, and one folder
   for programs.  All paths are seen from the folder of the workspace, so a file
   has the same name for each cask that uses it.  */

#include "tool/tool.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* All that `readcask` returned.  */
static vec (const cask_t *) casks;

/* Where `findwork` was called, or NULL if it went nowhere.  */
static const char *came;

/* Return the folder around FOLDER, or NULL if there is none to look at.  */
static const char *
above (const char *folder)
{
    const char *slash = strrchr (folder, '/');

    if (!strcmp (folder, ".") || !strcmp (folder, "..")
        || (slash && !strcmp (slash, "/..")) || !strcmp (folder, "/")
        || (!slash && isabsolute (folder)))
        return NULL;

    return !slash            ? "."
           : slash == folder ? "/"
                             : print ("%.*s", (int)(slash - folder), folder);
}

/* Return whether A and B are the same folder.  */
static bool
issame (const char *a, const char *b)
{
    struct info x, y;

    return !strcmp (a, b)
           || (lookat (a, &x) && lookat (b, &y) && x.file == y.file
               && x.volume == y.volume);
}

/* Return where the section for a workspace begins in TEXT, or NULL.  */
static char *
sectionin (char *text)
{
    for (char *at = text; at && (at = strstr (at, "[work]")); at++)
    {
        const char *line = at;

        while (line > text && strchr (" \t", line[-1]))
            line--;

        if (line == text || line[-1] == '\n')
            return at;
    }

    return NULL;
}

/* Return whether FOLDER has a cask.melo with a workspace.  */
static bool
haswork (const char *folder)
{
    const char *path = joined (folder, "cask.melo");
    size_t size;
    char *text = readall (path, &size);
    bool has = sectionin (text);

    free (text);

    return has;
}

/* Return the workspace that lists the cask in FOLDER, or NULL.  */
static const cask_t *
workof (const char *folder)
{
    for (const char *up = above (folder); up; up = above (up))
    {
        if (!haswork (up))
            continue;

        const cask_t *w = readcask (up);

        for (uint32_t i = 0; i < w->members.n; i++)
            if (issame (w->members.at[i], folder))
                return w;
    }

    return NULL;
}

const cask_t *
readcask (const char *folder)
{
    for (uint32_t i = 0; i < casks.n; i++)
        if (!strcmp (casks.at[i]->folder, folder))
            return casks.at[i];

    const cask_t *p = parsecask (folder, workof (folder));

    push (&casks, p);

    return p;
}

const cask_t *
caskof (const cask_t *w, sym_t name)
{
    const cask_t *found = NULL;

    if (w->name == name)
        found = w;

    for (uint32_t i = 0; i < w->members.n; i++)
    {
        const cask_t *p = readcask (w->members.at[i]);

        if (p->name != name)
            continue;

        if (found)
            die ("%s and %s have casks called `%s`", found->folder, p->folder,
                 textof (name));

        found = p;
    }

    return found;
}

const cask_t *
findwork (void)
{
    char path[4096];

    if (!thisfolder (path, sizeof path))
        die ("cannot find this folder");

    const char *start = print ("%s", path), *mine = start;

    while (mine && !exists (print ("%s/cask.melo", mine)))
        mine = above (mine);

    if (!mine)
        return NULL;

    const cask_t *w = workof (mine);
    const char *root = w ? w->folder : mine;
    size_t n = strlen (root);

    /* From here on, paths are seen from the root.  */
    casks.n = 0;
    probes.n = 0;

    if (strcmp (root, start))
    {
        came = start;

        if (!gofolder (root))
            die ("cannot go to %s", root);
    }

    if (!w)
        return readcask (".");

    /* A link can lead to another place than its name says.  */
    w = readcask (".");

    for (uint32_t i = 0; i < w->members.n; i++)
        if (issame (w->members.at[i], mine))
            return readcask (w->members.at[i]);

    return readcask (mine + n + 1);
}

const char *
fromuser (const char *path)
{
    return came && path && !isabsolute (path) ? print ("%s/%s", came, path)
                                              : path;
}

void
goback (void)
{
    if (came && !gofolder (came))
        die ("cannot go to %s", came);
}

void
joinwork (const cask_t *w, const char *folder)
{
    char root[4096];

    for (uint32_t i = 0; i < w->members.n; i++)
        if (issame (w->members.at[i], folder))
            return;

    size_t n = thisfolder (root, sizeof root) ? strlen (root) : 0;

    if (!strncmp (folder, root, n) && folder[n] == '/')
        folder += n + 1;

    const char *path = joined (w->folder, "cask.melo");
    size_t size;
    char *text = readall (path, &size);
    char *at = sectionin (text);

    /* Behind the last word of the list, or as a new one.  */
    char *list = at ? strstr (at, "\ncasks") : NULL;
    char *next = at ? strstr (at, "\n[") : NULL;

    if (!at)
        die ("cannot read %s", path);

    bool islist = list && (!next || list < next);
    char *end = islist ? list + 1 + strcspn (list + 1, "#\n") : at + 6;

    while (islist && strchr (" \t\r", end[-1]))
        end--;

    const char *new = print ("%.*s%s%s%s", (int)(end - text), text,
                             islist ? " " : "\ncasks = ", folder, end);

    if (!writeall (path, new, strlen (new)))
        die ("cannot write %s", path);

    free (text);
}

/* What others need.  */

const char *
folderof (const struct depend *d, const char *folder, bool isnew)
{
    const cask_t *w = readcask (folder)->work;

    if (!d->want && d->from == name_work)
    {
        if (!w)
            fail (d->pos, "this cask belongs to no workspace");

        const cask_t *p = caskof (w, d->name);

        if (p)
            return p->folder;

        for (uint32_t i = 0; i < w->depends.n; i++)
            if (w->depends.at[i].name == d->name
                && w->depends.at[i].from != name_work)
                return folderof (w->depends.at + i, w->folder, isnew);

        fail (d->pos, "the workspace has no cask `%s`, and none in its [dep]",
              textof (d->name));
    }

    const char *to
        = d->want ? fetch (d, isnew) : joined (folder, textof (d->from));

    /* A repository or a folder can have several casks.  */
    if (haswork (to))
    {
        const cask_t *p = caskof (readcask (to), d->name);

        return p ? p->folder : to;
    }

    return to;
}

/* A cask that the program needs.  */
struct need
{
    sym_t name; /* What others call it.  */
    const cask_t *cask;
    bool isdone; /* All that it needs is there.  */
};

typedef struct
{
    vec (struct need) all;
    nums_t order; /* The numbers of those that are done.  */
} needs_t;

/* Add all that P needs to LIST, in the order of their work.  */
static void
gather (const cask_t *p, bool isnew, needs_t *list)
{
    for (uint32_t i = 0; i < p->depends.n; i++)
    {
        const struct depend *d = p->depends.at + i;

        /* One program has one of these, and home.c takes them.  */
        if (d->name == name_core || d->name == name_std)
        {
            if (isnew && d->from != name_none)
                folderof (d, p->folder, true);

            continue;
        }

        const cask_t *x = readcask (folderof (d, p->folder, isnew));
        bool isknown = false;

        for (uint32_t k = 0; k < list->all.n; k++)
        {
            const struct need *y = list->all.at + k;
            bool isit = issame (y->cask->folder, x->folder);

            if (isit && !y->isdone)
                fail (d->pos, "casks need one another in a circle");

            if (y->name != d->name)
                continue;

            if (!isit)
                fail (d->pos, "two casks called `%s` are needed",
                      textof (d->name));

            isknown = true;
        }

        if (isknown)
            continue;

        uint32_t at = list->all.n;

        push (&list->all, (struct need){ d->name, x, false });
        gather (x, isnew, list);
        list->all.at[at].isdone = true;
        push (&list->order, at);
    }
}

void
adddepends (const cask_t *p, bool isnew)
{
    needs_t list = { 0 };

    push (&list.all, (struct need){ 0, p, false });
    gather (p, isnew, &list);

    for (uint32_t i = 0; i < list.order.n; i++)
    {
        const struct need *x = list.all.at + list.order.at[i];

        rootadd (x->name, joined (x->cask->folder, "src"), x->cask->feats,
                 &x->cask->late);
    }

    vecdrop (&list.all);
    vecdrop (&list.order);
}

void
updateall (const cask_t *p)
{
    const cask_t *w = p->work ? p->work : p;
    needs_t list = { 0 };

    for (uint32_t i = 0; i <= w->members.n; i++)
    {
        const cask_t *x = i ? readcask (w->members.at[i - 1]) : w;

        list.all.n = list.order.n = 0;
        push (&list.all, (struct need){ 0, x, false });
        gather (x, true, &list);
    }

    vecdrop (&list.all);
    vecdrop (&list.order);
}

void
printtree (const cask_t *p, int depth)
{
    printf ("%*s%s %s\n", depth * 2, "", textof (p->name), p->version);

    if (depth > 32)
        die ("casks need one another in a circle");

    for (uint32_t i = 0; i < p->depends.n; i++)
        if (p->depends.at[i].from != name_none)
            printtree (
                readcask (folderof (p->depends.at + i, p->folder, false)),
                depth + 1);
}
