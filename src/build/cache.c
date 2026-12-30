/* cache.c - The cache.

   Part of the LEM project, under the MIT License.
   SPDX-License-Identifier: MIT.  */

#include "build/unit.h"
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

const char *cachedir;
lemkey_t stamp;

/* The cache.  */

/* Return the path of the file for KEY.  */
char *
pathof_ (lemkey_t key, const char *kind)
{
    return print ("%s/%016" PRIx64 "%016" PRIx64 ".%s", cachedir, key.a, key.b,
                  kind);
}

char *
cacheload (lemkey_t key, const char *kind, size_t *size)
{
    return cachedir ? readall (pathof_ (key, kind), size) : NULL;
}

void
cachesave (lemkey_t key, const char *kind, const void *bytes, size_t size)
{
    /* Without the cache all works too, only slower.  */
    if (cachedir)
        writeall (pathof_ (key, kind), bytes, size);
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

/* Add the file at PATH to the stamp.  */
static void
stampfile (const char *path)
{
    size_t size;
    char *bytes = readall (path, &size);

    if (bytes)
        keyadd (&stamp, bytes, size);

    free (bytes);
}

void
setstamp (void)
{
    struct stat info;

    stampfile ("/proc/self/exe");
    stampfile (ownfile ("liblemgen.so"));

    /* LLVM is large, so its size and its time have to do.  */
    if (!stat (LEM_LLVM, &info))
    {
        keynum (&stamp, info.st_size);
        keynum (&stamp, info.st_mtim.tv_sec);
        keynum (&stamp, info.st_mtim.tv_nsec);
    }

    keynum (&stamp, options.isrelease);
}
