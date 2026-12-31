/* state.c - Whether something has changed since the last build.

   Part of the Melo project, under the MIT License.
   SPDX-License-Identifier: MIT

   For each file that was read or looked for, this keeps its size, its time and
   a hash of it.  A file is only read again if size or time are not the same, or
   if it changed so shortly before the last build that its time could lie.  */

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
    {
        s.size = info.size;
        s.inode = info.file;
        s.time = info.time;
    }

    return s;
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
isfresh (const char *path)
{
    size_t size;
    char *text = readall (statepath (path, true), &size);
    int64_t when;
    bool good = text && size > sizeof stamp + sizeof when
                && !memcmp (text, &stamp, sizeof stamp) && exists (path);

    if (good)
        memcpy (&when, text + sizeof stamp, sizeof when);

    for (char *at = text + sizeof stamp + sizeof when;
         good && at < text + size;)
    {
        struct seen old;

        memcpy (&old, at, sizeof old);

        const char *file = at + sizeof old;
        struct seen now = look (file);
        bool issure = now.size == old.size && now.time == old.time
                      && now.inode == old.inode && old.time + unsure < when;

        good = now.size == old.size
               && (issure || now.size == UINT64_MAX
                   || hashfile (file) == old.hash);
        at += sizeof old + old.length;
    }

    free (text);

    return good;
}

void
savestate (const char *path)
{
    /* Somebody else may write the program as well.  */
    push (&probes, path);

    size_t size = sizeof stamp + sizeof (int64_t);

    int64_t when = walltime ();

    for (uint32_t i = 0; i < probes.n; i++)
        size += sizeof (struct seen) + strlen (probes.at[i]) + 1;

    char *text = take (size), *at = text;

    at = put (at, &stamp, sizeof stamp);
    at = put (at, &when, sizeof when);

    for (uint32_t i = 0; i < probes.n; i++)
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
