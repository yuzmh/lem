/* cache.c - The cache.

   Part of the Melo project, under the MIT License.
   SPDX-License-Identifier: MIT

   A file is named by a hash of all that it was made from, so it is never old.
   Behind that is a hash of its bytes, as a computer that stops can leave half
   of a file.  Files that a build uses get a new time.  Once an hour, those go
   that nobody has used for two weeks, and the oldest if all are too large.  */

#include "unit.h"
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "stamp.h"

melokey_t stamp;

static const char *cachedir;
const char *statedir;

/* The folders of the cache, and for each the names of its files by the first
   half of their keys.  */
static const char *const kinds[] = { "obj", "proof", "lib" };
static vec (char *) names[countin (kinds)];
static map_t numbers[countin (kinds)];

/* The nanoseconds of a second.  */
#define second_ INT64_C (1000000000)

/* How many seconds a file stays without use, and between two looks.  */
#define mostage (14 * 24 * 3600)
#define cleaning 3600

/* How many seconds the time of a file that is used can be wrong.  */
#define mostlate (24 * 3600)

/* How many bytes stay.  */
#define mostbytes ((uint64_t)1 << 30)

/* The digits of a key, and of a hash.  */
#define keydigits 32
#define sumdigits 16

void
makefolder (const char *path)
{
    char *copy = print ("%s", path);

    if (newfolder (copy))
        return;

    for (char *at = copy + 1;; at++)
        if (!*at || *at == '/')
        {
            char old = *at;

            *at = 0;

            if (!newfolder (copy))
                die ("cannot make the folder %s: %s", copy, strerror (errno));

            *at = old;

            if (!old)
                return;
        }
}

uint64_t nremoved, removed;

bool
removeall (const char *path)
{
    return removetree (path, &nremoved, &removed);
}

/* Return a key for the name at the end of PATH.  */
static uint64_t
nameof_ (const char *path)
{
    const char *name = tailof (path);

    return hashof (name, strlen (name), 0);
}

void
removeothers (const char *folder, const map_t *kept)
{
    folder_t *d = openfolder (folder);

    for (const char *name; d && (name = nextfile (d));)
        if (!mapget (kept, nameof_ (name))
            && !removeall (print ("%s/%s", folder, name)))
            die ("cannot remove %s/%s: %s", folder, name, strerror (errno));

    if (d)
        closefolder (d);
}

void
cacheopen (const char *folder)
{
    cachedir = folder;
    statedir = print ("%s/last", folder);
    makefolder (statedir);

    for (size_t i = 0; i < countin (kinds); i++)
        makefolder (print ("%s/%s", folder, kinds[i]));
}

/* Return the hash that the name of a file with these BYTES ends with.  */
static uint64_t
sumof (const void *bytes, size_t size)
{
    return hashof (bytes, size, size);
}

/* Return the number of KIND in `kinds`.  */
static size_t
numberof_ (const char *kind)
{
    size_t k = 0;

    while (strcmp (kinds[k], kind))
        k++;

    return k;
}

/* Read which files the folder number K has.  */
static void
readnames (size_t k)
{
    folder_t *d = openfolder (print ("%s/%s", cachedir, kinds[k]));

    push (&names[k], NULL);

    for (const char *name; d && (name = nextfile (d));)
    {
        uint64_t key;

        if (strlen (name) != keydigits + sumdigits
            || sscanf (name, "%16" SCNx64, &key) != 1)
            continue;

        *mapat (&numbers[k], key) = names[k].n;
        push (&names[k], print ("%s", name));
    }

    if (d)
        closefolder (d);
}

char *
cacheload (melokey_t key, const char *kind, size_t *size, char **path)
{
    size_t k = numberof_ (kind);

    if (!cachedir)
        return NULL;

    if (!names[k].n)
        readnames (k);

    uint32_t at = mapget (&numbers[k], key.a);
    uint64_t second, sum;

    if (!at
        || sscanf (names[k].at[at] + keydigits / 2, "%16" SCNx64 "%16" SCNx64,
                   &second, &sum)
               != 2
        || second != key.b)
        return NULL;

    char *file = print ("%s/%s/%s", cachedir, kind, names[k].at[at]);
    char *bytes = readall (file, size);
    struct info info;

    if (!bytes)
        return NULL;

    if (sumof (bytes, *size) != sum)
    {
        remove (file);
        free (bytes);

        return NULL;
    }

    if (lookat (file, &info) && info.time + mostlate * second_ < walltime ())
        touch (file);

    if (path)
        *path = file;

    return bytes;
}

char *
cachefind (melokey_t key, const char *kind)
{
    char *path = NULL;
    size_t size;

    free (cacheload (key, kind, &size, &path));

    return path;
}

char *
cachesave (melokey_t key, const char *kind, const void *bytes, size_t size)
{
    if (!cachedir)
        return NULL;

    char *path = print ("%s/%s/%016" PRIx64 "%016" PRIx64 "%016" PRIx64,
                        cachedir, kind, key.a, key.b, sumof (bytes, size));

    return writeall (path, bytes, size) ? path : NULL;
}

/* A file of the cache.  */
struct entry
{
    int64_t time;
    uint64_t size;
    const char *path;
};

/* Compare two files by their time, the newest one first.  */
static int
bytime (const void *a, const void *b)
{
    int64_t x = ((const struct entry *)a)->time;
    int64_t y = ((const struct entry *)b)->time;

    return (x < y) - (x > y);
}

void
cacheclean (void)
{
    char *last = print ("%s/last/clean", cachedir);
    vec (struct entry) all = { 0 };
    struct info info;
    int64_t today = walltime ();
    uint64_t bytes = 0;

    if (lookat (last, &info) && info.time + cleaning * second_ > today)
        return;

    writeall (last, "", 0);

    for (size_t k = 0; k < countin (kinds); k++)
    {
        folder_t *d = openfolder (print ("%s/%s", cachedir, kinds[k]));

        for (const char *name; d && (name = nextfile (d));)
        {
            char *path = print ("%s/%s/%s", cachedir, kinds[k], name);

            if (*name != '.' && lookat (path, &info))
                push (&all, (struct entry){ info.time, info.size, path });
        }

        if (d)
            closefolder (d);
    }

    if (all.n)
        qsort (all.at, all.n, sizeof *all.at, bytime);

    for (uint32_t i = 0; i < all.n; i++)
    {
        bytes += all.at[i].size;

        if (bytes > mostbytes || all.at[i].time + mostage * second_ < today)
            remove (all.at[i].path);
    }

    vecdrop (&all);
}

char *
statepath (const char *path, bool isread)
{
    return print ("%s/%016" PRIx64 "%s", statedir,
                  hashof (path, strlen (path), 0), isread ? ".files" : "");
}

void
cacheprune (void)
{
    map_t kept = { 0 };
    folder_t *d = openfolder (statedir);

    *mapat (&kept, nameof_ ("clean")) = 1;

    /* Those of the programs that are there, and of what these are made.  */
    for (const char *name; d && (name = nextfile (d));)
    {
        size_t size;
        char *text = strchr (name, '.')
                         ? NULL
                         : readall (print ("%s/%s", statedir, name), &size);
        if (!text)
            continue;

        char *path = text + sizeof (struct made);

        if (size > sizeof (struct made) && exists (path))
        {
            *mapat (&kept, nameof_ (statepath (path, false))) = 1;
            *mapat (&kept, nameof_ (statepath (path, true))) = 1;

            for (char *at = path; at < text + size; at += strlen (at) + 1)
                *mapat (&kept, nameof_ (at)) = 1;
        }

        free (text);
    }

    if (d)
        closefolder (d);

    removeothers (statedir, &kept);
    char *proof = cachefind (toolkey (), "proof");

    if (proof)
        *mapat (&kept, nameof_ (proof)) = 1;

    for (size_t k = 0; k < countin (kinds); k++)
        removeothers (print ("%s/%s", cachedir, kinds[k]), &kept);

    /* Only the linker knows what these are for, and makes them again.  */
    removeall (print ("%s/lto", cachedir));
    mapdrop (&kept);
}

const char *
ownfolder (void)
{
    static const char *folder;

    if (folder)
        return folder;

    const char *path = ownpath ();

    if (!path)
        die ("cannot find the folder of melo");

    return folder = print ("%.*s", (int)(strrchr (path, '/') - path), path);
}

const char *
ownfile (const char *name)
{
    char *near = print ("%s/%s", ownfolder (), name);

    return exists (near) ? near : print ("%s/../lib/%s", ownfolder (), name);
}

/* Add the library at PATH to K, or the one beside `melo` with its name.  To
   read all of it would take longer than all else, so its size and its time have
   to do.  */
static void
addtool (melokey_t *k, const char *path)
{
    const char *near = print ("%s/%s", ownfolder (), tailof (path));
    struct info info;

    if (lookat (near, &info) || lookat (path, &info))
    {
        keynum (k, info.size);
        keynum (k, info.time);
    }
}

melokey_t
toolkey (void)
{
    static melokey_t key;

    if (!key.a)
    {
        /* CMake makes it of the sources of the compiler.  */
        keytext (&key, MELO_STAMP);
        addtool (&key, MELO_LLVM);
        addtool (&key, MELO_Z3);
    }

    return key;
}

melokey_t
setstamp (void)
{
    char folder[4096];
    melokey_t key = { 0 };

    keytext (&key, MELO_STAMP);
    keynum (&key, options.level);
    keynum (&key, options.isdebug);
    keytext (&key, target.name);

    for (const struct setting *s = settings; s->key; s++)
    {
        const char *value = *valueat (&machine, s);

        if (value)
        {
            keynum (&key, s->at);
            keytext (&key, value);
        }
    }

    for (uint32_t i = 0; i < options.defines.n; i++)
        keysym (&key, options.defines.at[i]);

    stamp = toolkey ();
    keynum (&stamp, key.a);
    keynum (&stamp, key.b);
    keynum (&stamp, options.lto | options.output << 8 | options.run << 16);
    keynum (&stamp, options.isalone);

    /* Debuggers look for the sources from here.  */
    if (options.isdebug && thisfolder (folder, sizeof folder))
        keytext (&stamp, folder);

    if (options.root)
        keytext (&stamp, options.root);

    return key;
}
