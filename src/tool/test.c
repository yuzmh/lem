/* test.c - Runs tests and benches.

   Part of the LEM project, under the MIT License.
   SPDX-License-Identifier: MIT

   Each runs in a process of its own, so that one that fails stops no other. The
   program gets the number of the function to run, and how often.  */

#include "tool/tool.h"
#include <fcntl.h>
#include <signal.h>
#include <spawn.h>
#include <stdio.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/wait.h>
#include <unistd.h>

extern char **environ;

/* A test that runs.  */
struct test
{
    pid_t pid;
    uint32_t which;
    int file; /* What it prints.  */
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

/* Return whether STATUS is that of a program that called `abort`.  Windows has
   no signals, so there it is a number.  */
static bool
isabort (int status)
{
    return WIFSIGNALED (status) ? WTERMSIG (status) == SIGABRT
                                : target.iswindows && WEXITSTATUS (status) == 3;
}

/* Start function number I of the program at PATH, which runs N times.  What it
   prints goes to FILE, unless this is -1.  */
static pid_t
start (const char *path, uint32_t i, uint64_t n, int file)
{
    char which[16], often[24], *args[mostwords + 4];
    int count = addrunner (args);
    posix_spawn_file_actions_t to;
    pid_t pid;

    snprintf (which, sizeof which, "%u", i);
    snprintf (often, sizeof often, "%" PRIu64, n);
    args[count++] = (char *)path;
    args[count++] = which;
    args[count++] = often;
    args[count] = NULL;
    posix_spawn_file_actions_init (&to);

    if (file >= 0)
    {
        posix_spawn_file_actions_adddup2 (&to, file, 1);
        posix_spawn_file_actions_adddup2 (&to, file, 2);
    }

    int bad = posix_spawnp (&pid, args[0], &to, NULL, args, environ);

    posix_spawn_file_actions_destroy (&to);

    if (bad)
        die ("cannot run %s: %s%s", args[0], strerror (bad),
             target.ishost ? "" : "; -e names what runs it");

    return pid;
}

/* Return whether the attribute `test` of D expects a panic.  */
static bool
ispanic (decl_t d)
{
    node_t a = attrof (D (d)->attrs, "test");

    return countof (N (a)->b)
           && !strcmp (textof (N (itemof (N (a)->b, 0))->a), "panic");
}

/* Print what the test T has printed.  */
static void
showtest (const struct test *t)
{
    char text[4096];
    ssize_t n = pread (t->file, text, sizeof text, 0);

    if (n > 0)
        printf ("%.*s", (int)n, text);
}

bool
runtests (const char *path, const nums_t *tests)
{
    struct test running[options.jobs];
    uint32_t next = 0, count = 0, bad = 0;
    double from = now ();

    while (next < tests->n || count)
    {
        while (next < tests->n && count < options.jobs)
        {
            struct test *t = running + count++;

            t->which = next++;
            t->file = memfd_create ("test", MFD_CLOEXEC);

            if (t->file < 0)
                die ("there is no memory");

            t->pid = start (path, t->which, 1, t->file);
        }

        int status;
        pid_t pid = waitpid (-1, &status, 0);
        uint32_t i = 0;

        while (i < count && running[i].pid != pid)
            i++;

        if (i == count)
            continue;

        inst_t f = tests->at[running[i].which];
        bool stopped = isabort (status);
        bool good = ispanic (F (f)->decl)
                        ? stopped
                        : WIFEXITED (status) && !WEXITSTATUS (status);

        if (!good || !options.isquiet)
            printf ("%s %s\n", good ? "ok    " : "FAILED", F (f)->name);

        if (!good || options.istold)
            showtest (running + i);

        bad += !good;
        close (running[i].file);
        running[i] = running[--count];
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
    int status;
    double from = now ();
    pid_t pid = start (path, i, n, -1);

    waitpid (pid, &status, 0);

    return WIFEXITED (status) && !WEXITSTATUS (status) ? now () - from : -1;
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
        const char *unit = each < 1e3   ? "ns"
                           : each < 1e6 ? "us"
                           : each < 1e9 ? "ms"
                                        : "s";
        double by = each < 1e3 ? 1 : each < 1e6 ? 1e3 : each < 1e9 ? 1e6 : 1e9;

        printf ("%-40s %9.3f %s  +%.0f %%\n", name, each / by, unit,
                (most - least) / (least - base) * 100);
    }

    return isbad;
}
