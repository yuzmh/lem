/* link.c - Makes the arguments of the linker.

   Part of the LEM project, under the MIT License.
   SPDX-License-Identifier: MIT

   A program needs the library for C, and the few instructions with which this
   starts a program.  Nothing of a compiler for C belongs to it: only a program
   that divides numbers of 128 bits, or has floats that the processor does not
   know, gets the functions for these from compiler-rt.  */

#include "build/unit.h"
#include <errno.h>
#include <glob.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

#ifdef __aarch64__
#define processor "aarch64"
#define loader "/lib/ld-linux-aarch64.so.1"
#else
#define processor "x86_64"
#define loader "/lib64/ld-linux-x86-64.so.2"
#endif

/* Return the last file that one of the PATTERNS fits, or NULL.  */
static const char *
findfile (const char *const *patterns)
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

    return NULL;
}

bool
needshelp (const nums_t *all)
{
    for (uint32_t i = 0; i < all->n; i++)
    {
        const mir_t *m = F (all->at[i])->mir;

        for (uint32_t p = 1; p < m->places.n; p++)
        {
            const typeinfo_t *t = T (baseof (m->places.at[p].type));

            if ((t->kind == t_int || t->kind == t_float) && t->bits != 8
                && (t->bits > 64 || (t->kind == t_float && t->bits < 32)))
                return true;
        }
    }

    return false;
}

bool
linkall (const char *path, const nums_t *libraries, const char *texts,
         bool ishelped)
{
    static const char *const starts[]
        = { "/usr/lib/Scrt1.o", "/usr/lib64/Scrt1.o",
            "/usr/lib/" processor "-linux-gnu/Scrt1.o", NULL };
    static const char *const helpers[]
        = { "/usr/lib/clang/*/lib/" processor "*linux*/libclang_rt.builtins.a",
            "/usr/lib/clang/*/lib/linux/libclang_rt.builtins-" processor ".a",
            "/usr/lib/llvm-*/lib/clang/*/lib/linux/"
            "libclang_rt.builtins-" processor ".a",
            "/usr/lib/gcc/" processor "*linux*/*/libgcc.a", NULL };
    vec (const char *) args = { 0 };
    char *new = print ("%s.new", path);
    bool good;

    if (options.output == out_lib)
    {
        for (uint32_t i = 0; i < w.jobs.n; i++)
            push (&args, w.jobs.at[i].path);

        push (&args, texts);
        good = w.pack (new, args.at, args.n);
    }
    else
    {
        push (&args, "ld.lld");
        push (&args, "-o");
        push (&args, new);

        for (uint32_t i = 0; i < w.jobs.n; i++)
            push (&args, w.jobs.at[i].path);

        push (&args, texts);

        if (options.output == out_obj)
            push (&args, "-r");
        else
        {
            const char *start = findfile (starts);

            if (!start)
                die ("cannot find Scrt1.o of the library for C");

            push (&args, options.output == out_dyn ? "-shared" : "-pie");
            push (&args, "--as-needed");
            push (&args, "--gc-sections");
            push (&args, "--hash-style=gnu");
            push (&args,
                  print ("-L%.*s", (int)(strrchr (start, '/') - start), start));

            if (options.output == out_exe)
            {
                push (&args, "-dynamic-linker");
                push (&args, loader);
                push (&args, start);
            }

            /* Folding equal functions and constants takes a moment.  */
            if (options.level > l_min)
            {
                push (&args, "--icf=all");
                push (&args, "-O2");
            }
            else
                push (&args, "-O0");

            if (options.level > l_min && !options.isdebug)
                push (&args, "-s");

            /* Only tools read the table of sections.  */
            if (options.level == l_size && !options.isdebug
                && options.output == out_exe)
            {
                push (&args, "-z");
                push (&args, "nosectionheader");
            }

            for (uint32_t i = 0; i < libraries->n; i++)
            {
                const char *name = textof (libraries->at[i]);

                push (&args, strchr (name, '/') ? name : print ("-l%s", name));
            }

            push (&args, "-lm");
            push (&args, "-lc");

            if (ishelped)
            {
                const char *helper = findfile (helpers);

                if (!helper)
                    die ("cannot find libclang_rt.builtins.a, which this "
                         "program needs for its numbers");

                push (&args, helper);
            }
        }

        if (options.lto)
        {
            push (&args, options.level == l_size ? "--lto-O2" : "--lto-O3");
            push (&args, options.level == l_size ? "--lto-CGO2" : "--lto-CGO3");
            push (&args, print ("--thinlto-jobs=%u", options.jobs));
            push (&args, print ("--thinlto-cache-dir=%s/../lto", statedir));
            push (&args, "--thinlto-cache-policy=prune_after=336h");
        }

        push (&args,
              print ("--threads=%u", options.jobs > 8 ? 8 : options.jobs));
        good = w.link (args.at, args.n);
    }

    vecdrop (&args);

    /* A program that runs keeps its old file.  */
    if (good && rename (new, path))
        die ("cannot write %s: %s", path, strerror (errno));

    if (!good)
        unlink (new);

    return good;
}
