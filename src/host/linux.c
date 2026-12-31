/* linux.c - What only Linux has.

   Part of the Melo project, under the MIT License.
   SPDX-License-Identifier: MIT.  */

#include "host/unix.h"
#include <sched.h>
#include <sys/mman.h>
#include <sys/resource.h>
#include <unistd.h>

const char *const libraryforms[2][4] = { { "lib%s.so" }, { "lib%s.so.%s" } };

void
advise (void *at, size_t size, bool isused)
{
    if (!isused)
    {
        /* To clear a large page takes longer than to check a small program. */
        madvise (at, size, MADV_NOHUGEPAGE);

        return;
    }

    madvise (at, size, MADV_HUGEPAGE);
    madvise (at, size, MADV_POPULATE_WRITE);
}

const char *
ownpath (void)
{
    static char path[4096];
    ssize_t n
        = path[0] ? 0 : readlink ("/proc/self/exe", path, sizeof path - 1);

    if (n > 0)
        path[n] = 0;

    return path[0] ? path : NULL;
}

const char *
systemroot (void)
{
    return "";
}

unsigned
processors (void)
{
    cpu_set_t mine;

    return sched_getaffinity (0, sizeof mine, &mine) ? 1 : CPU_COUNT (&mine);
}

long
peakmemory (void)
{
    struct rusage use;

    getrusage (RUSAGE_SELF, &use);

    return use.ru_maxrss;
}
