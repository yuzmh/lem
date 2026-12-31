/* test.c - Runs tests and benches.

   Part of the Melo project, under the MIT License.
   SPDX-License-Identifier: MIT

   Each runs in a process of its own, so that one that fails stops no other. The
   program gets the number of the function to run, and how often.  */

#include "tool/tool.h"
#include <stdio.h>
#include <string.h>

/* A test that runs.  */
struct test
{
    uint32_t which;
    FILE *file; /* What it prints.  */
};

int
addrunner (char **args)
{
    int n = 0;

    if (!options.runner)
        return 0;

    for (char *at = strtok (print ("%s", options.runner), " "); at;
         at = strtok (NULL, " "))
    {
        if (n == mostwords)
            die ("`%s` has too many words", options.runner);

        args[n++] = at;
    }

    return n;
}

/* Start function number I of the program at PATH, which runs N times.  What it
   prints goes to FILE, unless this is NULL.  */
static struct child
start (const char *path, uint32_t i, uint64_t n, FILE *file)
{
    char which[16], often[24], *args[mostwords + 4];
    int count = addrunner (args);
    struct child child;

    snprintf (which, sizeof which, "%u", i);
    snprintf (often, sizeof often, "%" PRIu64, n);
    args[count++] = (char *)path;
    args[count++] = which;
    args[count++] = often;
    args[count] = NULL;

    const char *why = startchild (&child, args, file);

    if (why)
        die ("cannot run %s: %s%s", args[0], why,
             target.ishost ? "" : "; -e names what runs it");

    return child;
}

/* Return whether the attribute `test` of D expects a panic.  */
static bool
ispanic (decl_t d)
{
    node_t a = attrof (D (d)->attrs, name_test);

    return countof (N (a)->b) && N (itemof (N (a)->b, 0))->a == name_panic;
}

/* Print what the test T has printed.  */
static void
showtest (const struct test *t)
{
    char text[4096];
    rewind (t->file);

    size_t n = fread (text, 1, sizeof text, t->file);

    printf ("%.*s", (int)n, text);
}

bool
runtests (const char *path, const nums_t *tests)
{
    struct test running[options.jobs];
    struct child children[options.jobs];
    uint32_t next = 0, count = 0, bad = 0;
    double from = now ();
    uint32_t most = options.jobs < mostchildren ? options.jobs : mostchildren;

    while (next < tests->n || count)
    {
        while (next < tests->n && count < most)
        {
            struct test *t = running + count;

            t->which = next++;
            t->file = scratch ();

            if (!t->file)
                die ("there is no temporary file");

            children[count++] = start (path, t->which, 1, t->file);
        }

        struct outcome end;
        uint32_t i = waitfor (children, count, &end);

        inst_t f = tests->at[running[i].which];
        /* Without signals, `abort` can also end with 3.  */
        bool stopped = end.isabort || (target.iswindows && end.status == 3);
        bool good = ispanic (F (f)->decl) ? stopped : !end.status;

        if (!good || !options.isquiet)
            printf ("%s %s\n", good ? "ok    " : "FAILED", F (f)->name);

        if (!good || options.istold)
            showtest (running + i);

        bad += !good;
        fclose (running[i].file);
        running[i] = running[--count];
        children[i] = children[count];
    }

    printf ("%u passed, %u failed in %.0f ms\n", tests->n - bad, bad,
            now () - from);

    return bad;
}

/* Return how many milliseconds function I needs for N runs, or -1 if it
   fails.  */
static double
timeof (const char *path, uint32_t i, uint64_t n)
{
    struct outcome end;
    double from = now ();
    struct child child = start (path, i, n, NULL);

    waitfor (&child, 1, &end);

    return !end.status ? now () - from : -1;
}

/* What a bench runs at least, in milliseconds, and how often it is measured. */
#define shortest 100
#define rounds 5

bool
runbenches (const char *path, const nums_t *benches)
{
    bool isbad = false;

    for (uint32_t i = 0; i < benches->n; i++)
    {
        const char *name = F (benches->at[i])->name;
        double once = timeof (path, i, 1);

        /* One start alone can be slow, as others use the computer too.  */
        for (int k = 1; k < rounds && once >= 0; k++)
        {
            double again = timeof (path, i, 1);

            once = again < once ? again : once;
        }

        double base = once < shortest ? once : 0, took = once;
        uint64_t n = 1;

        while (took >= 0 && took - base < shortest && n < UINT64_C (1) << 40)
        {
            n *= took - base > 1 ? 2 : 10;
            took = timeof (path, i, n);
        }

        double least = took, most = took;

        for (int k = 1; k < rounds && took >= 0; k++)
        {
            took = timeof (path, i, n);
            least = took < least ? took : least;
            most = took > most ? took : most;
        }

        if (took < 0)
        {
            printf ("%-40s failed\n", name);
            isbad = true;
            continue;
        }

        /* The start of the process does not belong to it.  */
        double each = (least - base) * 1e6 / (n > 1 ? n - 1 : 1);
        static const char *const units[] = { "ns", "us", "ms", "s" };
        int unit = 0;

        for (; unit < 3 && each >= 1e3; unit++)
            each
                /= 1e3;

        printf ("%-40s %9.3f %s  +%.0f %%\n", name, each, units[unit],
                (most - least) / (least - base) * 100);
    }

    return isbad;
}
