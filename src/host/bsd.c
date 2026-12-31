/* bsd.c - What FreeBSD, NetBSD and OpenBSD have.

   Part of the Melo project, under the MIT License.
   SPDX-License-Identifier: MIT.  */

#include "host/unix.h"

/* The others need it.  */
#include <sys/types.h>

#include <stdlib.h>
#include <string.h>
#include <sys/resource.h>
#include <sys/sysctl.h>
#include <unistd.h>

const char *const libraryforms[2][4]
    = { { "lib%s.so", "/usr/local/lib/lib%s.so", "/usr/pkg/lib/lib%s.so" },
        { "lib%s.so.%s", "/usr/local/lib/lib%s.so.%s",
          "/usr/pkg/lib/lib%s.so.%s" } };

void
advise (void *at, size_t size, bool isused)
{
    (void)at, (void)size, (void)isused;
}

#ifdef __OpenBSD__
/* This system does not say where a program is, so look as the shell did.  */
static bool
findown (char *to, size_t size)
{
    if (strchr (startname, '/'))
        return fullpath (startname, to, size);

    for (const char *at = getenv ("PATH"); at;)
    {
        size_t n = strcspn (at, ":");
        char path[4096];

        snprintf (path, sizeof path, "%.*s/%s", (int)n, at, startname);

        if (!access (path, X_OK))
            return fullpath (path, to, size);

        at = at[n] ? at + n + 1 : NULL;
    }

    return false;
}
#else
/* Ask the kernel.  */
static bool
findown (char *to, size_t size)
{
#ifdef __NetBSD__
    int name[] = { CTL_KERN, KERN_PROC_ARGS, -1, KERN_PROC_PATHNAME };
#else
    int name[] = { CTL_KERN, KERN_PROC, KERN_PROC_PATHNAME, -1 };
#endif

    return !sysctl (name, 4, to, &size, NULL, 0);
}
#endif

const char *
ownpath (void)
{
    static char path[4096];

    if (!path[0] && !findown (path, sizeof path))
        path[0] = 0;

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
    long n = sysconf (_SC_NPROCESSORS_ONLN);

    return n > 0 ? n : 1;
}

long
peakmemory (void)
{
    struct rusage use;

    getrusage (RUSAGE_SELF, &use);

    return use.ru_maxrss;
}
