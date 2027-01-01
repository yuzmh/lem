/* state.c - Whether something has changed since the last build.

   Part of the Melo project, under the MIT License.
   SPDX-License-Identifier: MIT

   For each file that was read or looked for, this keeps its size, its time and
   a hash of it.  A file is only read again if size or time are not the same, or
   if it changed so shortly before the last build that its time could lie.  Of
   one that is not there, it keeps the folder, which has another time when
   something new is in it.  The standard casks can be copied with all that is
   known of them, so their paths begin at a folder HOME, and no file has to be
   the same one as before.  */

#include "tool.h"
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

bool
aresame (const char *at, size_t size, const char *home)
{
    const char *end = at + size;
    int64_t when;

    if (size < sizeof when)
        return false;

    memcpy (&when, at, sizeof when);

    for (at += sizeof when; at < end;)
    {
        struct seen old;

        memcpy (&old, at, sizeof old);

        const char *file = at + sizeof old;

        at += sizeof old + old.length;

        if (home && *file != '/')
            file = print ("%s/%s", home, file);

        if (old.size == UINT64_MAX && isstill (file, &old, when))
            continue;

        struct seen now = look (file);
        bool issure = now.size == old.size && now.time == old.time
                      && (home || now.inode == old.inode)
                      && old.time + unsure < when;

        if (now.size != old.size
            || (!issure && now.size != UINT64_MAX
                && hashfile (file) != old.hash))
            return false;
    }

    return true;
}

bool
isfresh (const char *path, melokey_t key)
{
    size_t size;
    char *text = readall (statepath (path, true), &size);

    return text && size > sizeof key && !memcmp (text, &key, sizeof key)
           && exists (path)
           && aresame (text + sizeof key, size - sizeof key, NULL);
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

bool
addseen (chars_t *to, uint32_t from, const char *home)
{
    int64_t when = walltime ();
    size_t n = home ? strlen (home) : 0;

    tidyprobes (from);
    addbytes (to, &when, sizeof when);

    for (uint32_t i = from; i < probes.n; i++)
    {
        const char *path = probes.at[i];
        struct seen s = look (path);

        s.hash = hashfile (path);

        if (!isbuilt (path, s.hash))
            return false;

        if (home && !strncmp (path, home, n) && path[n] == '/')
            path += n + 1;

        s.length = strlen (path) + 1;
        addbytes (to, &s, sizeof s);
        addbytes (to, path, s.length);
    }

    return true;
}

void
savestate (const char *path, melokey_t key)
{
    chars_t text = { 0 };

    addbytes (&text, &key, sizeof key);

    if (addseen (&text, 0, NULL))
        writeall (statepath (path, true), text.at, text.n);

    vecdrop (&text);
}
