/* cache.c - The cache.

   Part of the LEM project, under the MIT License.
   SPDX-License-Identifier: MIT

   A file is named by a hash of all that it was made from, so it is never wrong,
   and never has to be compared or replaced.  Files that a build uses get a new
   time, and once a day those that nobody has used for two weeks go.  */

#include "build/unit.h"
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <ftw.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

lemkey_t stamp;

static const char *cachedir;
const char *statedir;

/* The folders of the cache.  */
static const char *const kinds[] = { "obj", "proof" };

/* How many seconds a file stays without use, and between two looks.  */
#define mostage (14 * 24 * 3600)
#define cleaning (24 * 3600)

void
makefolder (const char *path)
{
    char *copy = print ("%s", path);

    if (!mkdir (copy, 0777) || errno == EEXIST)
        return;

    for (char *at = copy + 1;; at++)
        if (!*at || *at == '/')
        {
            char old = *at;

            *at = 0;

            if (mkdir (copy, 0777) && errno != EEXIST)
                die ("cannot make the folder %s: %s", copy, strerror (errno));

            *at = old;

            if (!old)
                return;
        }
}

/* Remove one file or an empty folder.  */
static int
removeone (const char *path, const struct stat *info, int kind, struct FTW *f)
{
    (void)info, (void)kind, (void)f;

    return remove (path);
}

bool
removefolder (const char *path)
{
    return !nftw (path, removeone, 32, FTW_DEPTH | FTW_PHYS | FTW_MOUNT)
           || errno == ENOENT;
}

void
cacheopen (const char *folder)
{
    cachedir = folder;
    statedir = print ("%s/last", folder);
    makefolder (statedir);

    for (size_t i = 0; i < sizeof kinds / sizeof *kinds; i++)
        makefolder (print ("%s/%s", folder, kinds[i]));
}

char *
cachepath (lemkey_t key, const char *kind)
{
    return print ("%s/%s/%016" PRIx64 "%016" PRIx64, cachedir, kind, key.a,
                  key.b);
}

char *
cacheload (lemkey_t key, const char *kind, size_t *size)
{
    return cachedir ? readall (cachepath (key, kind), size) : NULL;
}

void
cachesave (lemkey_t key, const char *kind, const void *bytes, size_t size)
{
    /* Without the cache all works too, only slower.  */
    if (cachedir)
        writeall (cachepath (key, kind), bytes, size);
}

bool
cachehas (const char *path)
{
    struct stat info;

    if (stat (path, &info))
        return false;

    /* Once a day is enough.  */
    if (info.st_mtim.tv_sec + cleaning < time (NULL))
        utimensat (AT_FDCWD, path, NULL, 0);

    return true;
}

void
cacheclean (void)
{
    char *last = print ("%s/last/clean", cachedir);
    struct stat info;
    time_t today = time (NULL);

    if (!stat (last, &info) && info.st_mtim.tv_sec + cleaning > today)
        return;

    writeall (last, "", 0);

    for (size_t i = 0; i < sizeof kinds / sizeof *kinds; i++)
    {
        DIR *folder = opendir (print ("%s/%s", cachedir, kinds[i]));

        for (struct dirent *x; folder && (x = readdir (folder));)
            if (*x->d_name != '.'
                && !fstatat (dirfd (folder), x->d_name, &info, 0)
                && info.st_mtim.tv_sec + mostage < today)
                unlinkat (dirfd (folder), x->d_name, 0);

        if (folder)
            closedir (folder);
    }
}

/* Return the path of the file NAME that belongs to the compiler.  */
const char *
ownfile (const char *name)
{
    char path[4096];
    ssize_t n = readlink ("/proc/self/exe", path, sizeof path - 1);

    if (n <= 0)
        die ("cannot find the folder of lem");

    path[n] = 0;
    *strrchr (path, '/') = 0;

    char *near = print ("%s/%s", path, name);

    return access (near, R_OK) ? print ("%s/../lib/%s", path, name) : near;
}

/* Add the file at PATH to the stamp.  Its size and its time have to do, as to
   read it would take longer than all else.  */
static void
stampfile (const char *path)
{
    struct stat info;

    if (stat (path, &info))
        return;

    keynum (&stamp, info.st_size);
    keynum (&stamp, info.st_ino);
    keynum (&stamp, info.st_mtim.tv_sec);
    keynum (&stamp, info.st_mtim.tv_nsec);
}

void
setstamp (void)
{
    stampfile ("/proc/self/exe");
    stampfile (ownfile ("liblemgen.so"));
    stampfile (LEM_LLVM);
    keynum (&stamp, options.level | options.lto << 8 | options.output << 16
                        | options.run << 24);
    keynum (&stamp, options.isdebug);
    keynum (&stamp, options.isalone);
    keyadd (&stamp, target.name, strlen (target.name));

    for (const struct setting *s = settings; s->key; s++)
    {
        const char *value = *valueat (s);

        if (value)
        {
            keynum (&stamp, s->at);
            keyadd (&stamp, value, strlen (value));
        }
    }

    if (options.root)
        keyadd (&stamp, options.root, strlen (options.root));

    for (uint32_t i = 0; i < options.defines.n; i++)
        keyadd (&stamp, textof (options.defines.at[i]),
                lenof (options.defines.at[i]));
}
