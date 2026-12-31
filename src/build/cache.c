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
#include <stdlib.h>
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

uint64_t nremoved, removed;

/* Remove one file or an empty folder.  */
static int
removeone (const char *path, const struct stat *info, int kind, struct FTW *f)
{
    (void)f;

    if (remove (path))
        return -1;

    if (kind != FTW_DP)
    {
        nremoved++;
        removed += info->st_size;
    }

    return 0;
}

bool
removeall (const char *path)
{
    return !nftw (path, removeone, 32, FTW_DEPTH | FTW_PHYS | FTW_MOUNT)
           || errno == ENOENT;
}

/* Return a key for the name at the end of PATH.  */
static uint64_t
nameof_ (const char *path)
{
    const char *slash = strrchr (path, '/'), *name = slash ? slash + 1 : path;

    return hashof (name, strlen (name), 0);
}

void
removeothers (const char *folder, const map_t *kept)
{
    DIR *d = opendir (folder);

    for (struct dirent *x; d && (x = readdir (d));)
        if (strcmp (x->d_name, ".") && strcmp (x->d_name, "..")
            && !mapget (kept, nameof_ (x->d_name))
            && !removeall (print ("%s/%s", folder, x->d_name)))
            die ("cannot remove %s/%s: %s", folder, x->d_name,
                 strerror (errno));

    if (d)
        closedir (d);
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

    for (size_t i = 0; i < countin (kinds); i++)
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
    DIR *d = opendir (statedir);

    *mapat (&kept, nameof_ ("clean")) = 1;

    /* The key of a program, its path, and those of its objects.  */
    for (struct dirent *x; d && (x = readdir (d));)
    {
        size_t size;
        char *text
            = strchr (x->d_name, '.')
                  ? NULL
                  : readall (print ("%s/%s", statedir, x->d_name), &size);
        if (!text)
            continue;

        char *path = text + sizeof (lemkey_t);

        if (size > sizeof (lemkey_t) && !access (path, F_OK))
        {
            *mapat (&kept, nameof_ (statepath (path, false))) = 1;
            *mapat (&kept, nameof_ (statepath (path, true))) = 1;

            for (char *at = path; at < text + size; at += strlen (at) + 1)
                *mapat (&kept, nameof_ (at)) = 1;
        }

        free (text);
    }

    if (d)
        closedir (d);

    removeothers (statedir, &kept);
    removeothers (print ("%s/obj", cachedir), &kept);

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

    char path[4096];
    ssize_t n = readlink ("/proc/self/exe", path, sizeof path - 1);

    if (n <= 0)
        die ("cannot find the folder of lem");

    path[n] = 0;
    *strrchr (path, '/') = 0;

    return folder = print ("%s", path);
}

const char *
ownfile (const char *name)
{
    char *near = print ("%s/%s", ownfolder (), name);

    return access (near, R_OK) ? print ("%s/../lib/%s", ownfolder (), name)
                               : near;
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
    keytext (&stamp, target.name);

    for (const struct setting *s = settings; s->key; s++)
    {
        const char *value = *valueat (&machine, s);

        if (value)
        {
            keynum (&stamp, s->at);
            keytext (&stamp, value);
        }
    }

    if (options.root)
        keytext (&stamp, options.root);

    for (uint32_t i = 0; i < options.defines.n; i++)
        keysym (&stamp, options.defines.at[i]);
}
