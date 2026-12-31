/* state.c - Whether something has changed since the last build.

   Part of the LEM project, under the MIT License.
   SPDX-License-Identifier: MIT

   For each file that was read or looked for, this keeps its size, its time and
   a hash of it.  A file is only read again if size or time are not the same, or
   if it changed so shortly before the last build that its time could lie.  */

#include "tool/tool.h"
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

struct seen
{
    uint64_t hash, size, inode;
    int64_t time;    /* In nanoseconds.  */
    uint64_t length; /* Of the path behind this.  */
};

/* A time is only sure when it is older than this.  */
#define unsure 20000000

static int64_t
nanos (struct timespec t)
{
    return t.tv_sec * INT64_C (1000000000) + t.tv_nsec;
}

/* Return what the file at PATH is like, without its hash.  */
static struct seen
look (const char *path)
{
    struct seen s = { .size = UINT64_MAX, .length = strlen (path) + 1 };
    struct stat info;

    if (!stat (path, &info) && S_ISREG (info.st_mode))
    {
        s.size = info.st_size;
        s.inode = info.st_ino;
        s.time = nanos (info.st_mtim);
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
    for (uint32_t i = 1; i < files.n; i++)
    {
        const file_t *f = files.at + i;

        if (!strcmp (f->path, path))
            return hashof (f->text, f->size, 1) == hash;
    }

    return true;
}

/* Return where the state of the build at PATH is.  */
static char *
placeof_ (const char *path)
{
    return print ("%s/%016" PRIx64 ".files", statedir,
                  hashof (path, strlen (path), 1));
}

bool
isfresh (const char *path)
{
    size_t size;
    char *text = readall (placeof_ (path), &size);
    int64_t when;
    bool good = text && size > sizeof stamp + sizeof when
                && !memcmp (text, &stamp, sizeof stamp) && !access (path, R_OK);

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
    struct timespec t;

    /* Somebody else may write the program as well.  */
    push (&probes, path);

    size_t size = sizeof stamp + sizeof (int64_t);

    clock_gettime (CLOCK_REALTIME, &t);

    int64_t when = nanos (t);

    for (uint32_t i = 0; i < probes.n; i++)
        size += sizeof (struct seen) + strlen (probes.at[i]) + 1;

    char *text = take (size), *at = text;

    at = mempcpy (at, &stamp, sizeof stamp);
    at = mempcpy (at, &when, sizeof when);

    for (uint32_t i = 0; i < probes.n; i++)
    {
        struct seen s = look (probes.at[i]);

        s.hash = hashfile (probes.at[i]);

        if (!isbuilt (probes.at[i], s.hash))
            return;
        at = mempcpy (at, &s, sizeof s);
        at = mempcpy (at, probes.at[i], s.length);
    }

    writeall (placeof_ (path), text, size);
}
