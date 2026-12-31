/* macos.c - What only macOS has.

   Part of the Melo project, under the MIT License.
   SPDX-License-Identifier: MIT.  */

#include "host/unix.h"
#include <mach-o/dyld.h>
#include <stdlib.h>
#include <sys/resource.h>
#include <unistd.h>

/* Homebrew has its libraries where the system does not look for them.  */
const char *const libraryforms[2][4] = {
    { "lib%s.dylib", "/opt/homebrew/lib/lib%s.dylib",
      "/usr/local/lib/lib%s.dylib" },
    { "lib%s.%s.dylib", "/opt/homebrew/lib/lib%s.%s.dylib",
      "/usr/local/lib/lib%s.%s.dylib" },
};

void
advise (void *at, size_t size, bool isused)
{
    (void)at, (void)size, (void)isused;
}

const char *
ownpath (void)
{
    static char path[4096];
    char found[4096];
    uint32_t size = sizeof found;

    if (!path[0] && !_NSGetExecutablePath (found, &size))
        if (!fullpath (found, path, sizeof path))
            path[0] = 0;

    return path[0] ? path : NULL;
}

const char *
systemroot (void)
{
    /* Where `xcrun` would look, which is another program.  */
    static const char *const sdks[] = {
        "/Library/Developer/CommandLineTools/SDKs/MacOSX.sdk",
        "/Applications/Xcode.app/Contents/Developer/Platforms/"
        "MacOSX.platform/Developer/SDKs/MacOSX.sdk",
    };
    const char *named = getenv ("SDKROOT");

    if (named && *named)
        return named;

    return exists (sdks[0]) || !exists (sdks[1]) ? sdks[0] : sdks[1];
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

    /* This one counts bytes.  */
    return use.ru_maxrss / 1024;
}
