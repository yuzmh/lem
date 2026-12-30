/* link.c - Makes the arguments of the linker.

   Part of the LEM project, under the MIT License.
   SPDX-License-Identifier: MIT.  */

#include "build/unit.h"
#include <errno.h>
#include <glob.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

/* Return the first file that PATTERN fits, or fail.  */
static const char *
findfile (const char *const *patterns, const char *what)
{
    for (; *patterns; patterns++)
    {
        glob_t g;
        const char *path = NULL;

        if (!glob (*patterns, 0, NULL, &g) && g.gl_pathc)
            path = print ("%s", g.gl_pathv[g.gl_pathc - 1]);

        globfree (&g);

        if (path)
            return path;
    }

    die ("cannot find %s, which programs need", what);
}

/* Link all object files as OUTPUT.  */
bool
linkall (const char *output, const nums_t *libraries)
{
    static const char *const starts[]
        = { "/usr/lib/Scrt1.o", "/usr/lib64/Scrt1.o", "/usr/lib/*/Scrt1.o",
            NULL };
    static const char *const gccs[]
        = { "/usr/lib/gcc/*linux*/*/libgcc.a",
            "/usr/lib64/gcc/*linux*/*/libgcc.a", NULL };
    static const char *const loaders[]
        = { "/lib64/ld-linux-x86-64.so.2", "/lib/ld-linux-aarch64.so.1", NULL };
    const char *start = findfile (starts, "Scrt1.o of the library for C");
    const char *folder
        = print ("%.*s", (int)(strrchr (start, '/') - start), start);
    vec (const char *) args = { 0 };
    char *new = print ("%s.new", output);

    push (&args, "ld.lld");
    push (&args, "-pie");
    push (&args, "--as-needed");
    push (&args, "-dynamic-linker");
    push (&args, findfile (loaders, "the loader of programs"));
    push (&args, "-o");
    push (&args, new);

    if (options.isrelease)
        push (&args, "-s");

    push (&args, start);
    push (&args, print ("%s/crti.o", folder));

    for (uint32_t i = 0; i < w.jobs.n; i++)
        push (&args, w.jobs.at[i].path);

    push (&args, print ("-L%s", folder));

    for (uint32_t i = 0; i < libraries->n; i++)
        push (&args, print ("-l%s", textof (libraries->at[i])));

    push (&args, "-lm");
    push (&args, "-lc");
    push (&args, findfile (gccs, "libgcc.a"));
    push (&args, print ("%s/crtn.o", folder));

    bool good = w.link (args.at, args.n);

    free (args.at);

    /* A program that runs keeps its old file.  */
    if (good && rename (new, output))
        die ("cannot write %s: %s", output, strerror (errno));

    if (!good)
        unlink (new);

    return good;
}
