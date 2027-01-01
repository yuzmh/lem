/* state.c - Whether something has changed since the last build.

   Part of the Melo project, under the MIT License.
   SPDX-License-Identifier: MIT

   For each file that was read or looked for, this keeps its size, its time and
   a hash of it.  A file is only read again if size or time are not the same, or
   if it changed so shortly before the last build that its time could lie.  Of
   one that is not there, it keeps the folder, which has another time when
   something new is in it.  */

#include "tool/tool.h"
#include <stdlib.h>
#include <string.h>

struct seen
{
    uint64_t hash, size, inode;
    int64_t time;    /* In nanoseconds.  */
    uint64_t length; /* Of the path behind this.  */
};

/* A time is only sure when it is older than this.  */
#define unsure 20000000

/* Return what the file at PATH is like, without its hash.  */
static struct seen
look (const char *path)
{
    struct seen s = { .size = UINT64_MAX, .length = strlen (path) + 1 };
    struct info info;

    if (lookat (path, &info) && info.isfile)
        s.size = info.size;
    else if (!lookat (print ("%.*s", (int)(tailof (path) - path), path), &info))
        return s;

    s.inode = info.file;
    s.time = info.time;

    return s;
}

/* Return whether the folder of the file at PATH, which was not there, is as OLD
   says and was so before WHEN.  Many of these come one after another.  */
static bool
isstill (const char *path, const struct seen *old, int64_t when)
{
    static const char *last;
    static struct info info;
    static bool is;
    size_t n = tailof (path) - path;

    if (!last || strncmp (last, path, n) || tailof (last) != last + n)
    {
        last = path;
        is = lookat (print ("%.*s", (int)n, path), &info);
    }

    return is && info.time == old->time && info.file == old->inode
           && old->time + unsure < when;
}

/* Return a hash of the file at PATH.  */
static uint64_t
hashfile (const char *path)
{
    size_t size;
    char *bytes = readall (path, &size);
    uint64_t hash = bytes ? hashof (bytes, size, 1) : 0;

    free (bytes);

    return hash;
}

/* Return whether the file at PATH, whose hash is HASH, has what was built.  It
   can have changed since it was read.  */
static bool
isbuilt (const char *path, uint64_t hash)
{
    for (uint32_t i = 2; i < files.n; i++)
    {
        const file_t *f = files.at + i;

        if (!strcmp (f->path, path))
            return hashof (f->text, f->size, 1) == hash;
    }

    return true;
}

/* Copy the SIZE bytes at FROM to AT, and return what is behind them.  */
static char *
put (char *at, const void *from, size_t size)
{
    memcpy (at, from, size);

    return at + size;
}

bool
isfresh (const char *path, melokey_t key)
{
    size_t size;
    char *text = readall (statepath (path, true), &size);
    int64_t when;
    bool good = text && size > sizeof key + sizeof when
                && !memcmp (text, &key, sizeof key) && exists (path);

    if (good)
        memcpy (&when, text + sizeof key, sizeof when);

    for (char *at = text + sizeof key + sizeof when; good && at < text + size;)
    {
        struct seen old;

        memcpy (&old, at, sizeof old);

        const char *file = at + sizeof old;

        at += sizeof old + old.length;

        if (old.size == UINT64_MAX && isstill (file, &old, when))
            continue;

        struct seen now = look (file);
        bool issure = now.size == old.size && now.time == old.time
                      && now.inode == old.inode && old.time + unsure < when;

        good = now.size == old.size
               && (issure || now.size == UINT64_MAX
                   || hashfile (file) == old.hash);
    }

    return good;
}

/* Compare two paths, for `qsort`.  */
static int
comparepaths (const void *a, const void *b)
{
    return strcmp (*(const char *const *)a, *(const char *const *)b);
}

/* Sort the probes from number FROM on, so that those of one folder are
   together, and keep each once.  */
static void
tidyprobes (uint32_t from)
{
    uint32_t n = from;

    qsort (probes.at + from, probes.n - from, sizeof *probes.at, comparepaths);

    for (uint32_t i = from; i < probes.n; i++)
        if (n == from || strcmp (probes.at[i], probes.at[n - 1]))
            probes.at[n++] = probes.at[i];

    probes.n = n;
}

void
savestate (const char *path, melokey_t key, uint32_t from)
{
    size_t size = sizeof key + sizeof (int64_t);
    int64_t when = walltime ();

    tidyprobes (from);

    for (uint32_t i = from; i < probes.n; i++)
        size += sizeof (struct seen) + strlen (probes.at[i]) + 1;

    char *text = take (size), *at = text;

    at = put (at, &key, sizeof key);
    at = put (at, &when, sizeof when);

    for (uint32_t i = from; i < probes.n; i++)
    {
        struct seen s = look (probes.at[i]);

        s.hash = hashfile (probes.at[i]);

        if (!isbuilt (probes.at[i], s.hash))
            return;
        at = put (at, &s, sizeof s);
        at = put (at, probes.at[i], s.length);
    }

    writeall (statepath (path, true), text, size);
}
