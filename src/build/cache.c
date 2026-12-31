/* cache.c - The cache.

   Part of the LEM project, under the MIT License.
   SPDX-License-Identifier: MIT

   A file is named by a hash of all that it was made from, so it is never old.
   Behind that is a hash of its bytes, as a computer that stops can leave half
   of a file.  Files that a build uses get a new time.  Once an hour, those go
   that nobody has used for two weeks, and the oldest if all are too large.  */

#include "build/unit.h"
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <ftw.h>
#include <link.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

lemkey_t stamp;

static const char *cachedir;
const char *statedir;

/* The folders of the cache, and for each the names of its files by the first
   half of their keys.  */
static const char *const kinds[] = { "obj", "proof" };
static vec (char *) names[countin (kinds)];
static map_t numbers[countin (kinds)];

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
    DIR *d = opendir (print ("%s/%s", cachedir, kinds[k]));

    push (&names[k], NULL);

    for (struct dirent *x; d && (x = readdir (d));)
    {
        uint64_t key;

        if (strlen (x->d_name) != keydigits + sumdigits
            || sscanf (x->d_name, "%16" SCNx64, &key) != 1)
            continue;

        *mapat (&numbers[k], key) = names[k].n;
        push (&names[k], print ("%s", x->d_name));
    }

    if (d)
        closedir (d);
}

char *
cacheload (lemkey_t key, const char *kind, size_t *size, char **path)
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
    struct stat info;

    if (!bytes)
        return NULL;

    if (sumof (bytes, *size) != sum)
    {
        unlink (file);
        free (bytes);

        return NULL;
    }

    if (!stat (file, &info) && info.st_mtim.tv_sec + mostlate < time (NULL))
        utimensat (AT_FDCWD, file, NULL, 0);

    if (path)
        *path = file;

    return bytes;
}

char *
cachefind (lemkey_t key, const char *kind)
{
    char *path = NULL;
    size_t size;

    free (cacheload (key, kind, &size, &path));

    return path;
}

char *
cachesave (lemkey_t key, const char *kind, const void *bytes, size_t size)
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
    struct stat info;
    time_t today = time (NULL);
    uint64_t bytes = 0;

    if (!stat (last, &info) && info.st_mtim.tv_sec + cleaning > today)
        return;

    writeall (last, "", 0);

    for (size_t k = 0; k < countin (kinds); k++)
    {
        DIR *d = opendir (print ("%s/%s", cachedir, kinds[k]));

        for (struct dirent *x; d && (x = readdir (d));)
            if (*x->d_name != '.' && !fstatat (dirfd (d), x->d_name, &info, 0))
                push (&all, (struct entry){ info.st_mtim.tv_sec, info.st_size,
                                            print ("%s/%s/%s", cachedir,
                                                   kinds[k], x->d_name) });

        if (d)
            closedir (d);
    }

    if (all.n)
        qsort (all.at, all.n, sizeof *all.at, bytime);

    for (uint32_t i = 0; i < all.n; i++)
    {
        bytes += all.at[i].size;

        if (bytes > mostbytes || all.at[i].time + mostage < today)
            unlink (all.at[i].path);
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
    DIR *d = opendir (statedir);

    *mapat (&kept, nameof_ ("clean")) = 1;

    /* Those of the programs that are there, and of what these are made.  */
    for (struct dirent *x; d && (x = readdir (d));)
    {
        size_t size;
        char *text
            = strchr (x->d_name, '.')
                  ? NULL
                  : readall (print ("%s/%s", statedir, x->d_name), &size);
        if (!text)
            continue;

        char *path = text + sizeof (struct made);

        if (size > sizeof (struct made) && !access (path, F_OK))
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

/* Add the number to K that the linker made of the file FD, and return whether
   it has one.  */
static bool
addbuild (lemkey_t *k, int fd)
{
    ElfW (Ehdr) head;
    ElfW (Phdr) part;
    _Alignas (8) char notes[4096];

    if (pread (fd, &head, sizeof head, 0) != sizeof head
        || memcmp (head.e_ident, ELFMAG, SELFMAG))
        return false;

    for (int i = 0; i < head.e_phnum; i++)
    {
        if (pread (fd, &part, sizeof part, head.e_phoff + i * sizeof part)
            != sizeof part)
            return false;

        if (part.p_type != PT_NOTE || part.p_filesz > sizeof notes
            || pread (fd, notes, part.p_filesz, part.p_offset)
                   != (ssize_t)part.p_filesz)
            continue;

        for (size_t at = 0; at + sizeof (ElfW (Nhdr)) <= part.p_filesz;)
        {
            const ElfW (Nhdr) *n = (const void *)(notes + at);
            size_t name = at + sizeof *n,
                   from = name + ((n->n_namesz + 3) & ~3u);

            at = (from + n->n_descsz + part.p_align - 1) & -part.p_align;

            if (from + n->n_descsz > part.p_filesz)
                break;

            if (n->n_type == NT_GNU_BUILD_ID && n->n_namesz == 4
                && !memcmp (notes + name, "GNU", 4))
                return keyadd (k, notes + from, n->n_descsz), true;
        }
    }

    return false;
}

/* Add the file at PATH to K: to read all of it would take longer than all else,
   so without a number its size and its time have to do.  */
static void
addtool (lemkey_t *k, const char *path)
{
    int fd = open (path, O_RDONLY | O_CLOEXEC);
    struct stat info;

    if (fd < 0)
        return;

    if (!addbuild (k, fd) && !fstat (fd, &info))
    {
        keynum (k, info.st_size);
        keynum (k, info.st_mtim.tv_sec);
    }

    close (fd);
}

lemkey_t
toolkey (void)
{
    static lemkey_t key;

    if (!key.a)
    {
        addtool (&key, "/proc/self/exe");
        addtool (&key, ownfile ("liblemgen.so"));
        addtool (&key, LEM_LLVM);
        addtool (&key, LEM_Z3);
    }

    return key;
}

void
setstamp (void)
{
    char folder[4096];

    stamp = toolkey ();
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

    /* Debuggers look for the sources from here.  */
    if (options.isdebug && getcwd (folder, sizeof folder))
        keytext (&stamp, folder);

    if (options.root)
        keytext (&stamp, options.root);

    for (uint32_t i = 0; i < options.defines.n; i++)
        keysym (&stamp, options.defines.at[i]);
}
