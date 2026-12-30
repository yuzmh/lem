/* main.c - The commands.

   Part of the LEM project, under the MIT License.
   SPDX-License-Identifier: MIT

   A package is a folder with a file lem.em, which only has inner attributes:

     #![package("demo", "0.1.0")]
     #![depend(shapes = "../shapes")]
     #![link("z")]
     #![forbid(unsafe)]

   So the manifest needs no language of its own.  The sources are in src, where
   main.em is a program and lib.em is what other packages use.  */

#define _GNU_SOURCE
#include "lem.h"
#include <errno.h>
#include <fcntl.h>
#include <pthread.h>
#include <sched.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/resource.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

struct options options;

static const char usage[]
    = "lem " LEM_VERSION "\n\n"
      "  lem new NAME      make a package\n"
      "  lem init          make one in this folder\n"
      "  lem build [FILE]  build the package, or one file\n"
      "  lem run [FILE]    build and run it; arguments follow --\n"
      "  lem check [FILE]  only look for errors\n"
      "  lem test [FILE]   run the functions with #[test]\n"
      "  lem clean         remove what lem has built\n\n"
      "  -r      optimize for speed\n"
      "  -o OUT  the path of the program\n"
      "  -j N    use N threads\n"
      "  -f TEXT only tests with TEXT in their name\n"
      "  -c      show the checks that stay for run time\n"
      "  -t      show how long each step takes\n"
      "  -m      print MIR\n"
      "  -l      print LLVM IR\n";

/* What the command line and the manifest say.  */
static struct
{
    const char *command, *file, *filter;
    char **rest;      /* The arguments for the program.  */
    const char *name; /* Of the package.  */
    nums_t libraries;
    feats_t feats;
    const char *output, *state;
    int status;
} p = { .feats = { f_default, 0 } };

/* Make the folder PATH and all before it.  */
static void
makefolder (const char *path)
{
    char *copy = print ("%s", path);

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

/* Write TEXT to PATH, unless there is such a file.  */
static void
writenew (const char *path, const char *text)
{
    if (!access (path, F_OK))
        die ("%s already exists", path);

    if (!writeall (path, text, strlen (text)))
        die ("cannot write %s", path);
}

/* Make a package called NAME in FOLDER.  */
static void
newpackage (const char *folder, const char *name)
{
    for (const char *c = name; *c; c++)
        if (!strchr ("abcdefghijklmnopqrstuvwxyz0123456789_", *c)
            || (c == name && *c >= '0' && *c <= '9'))
            die ("the name of a package has small letters, digits and _");

    if (!*name)
        die ("a package needs a name");

    makefolder (print ("%s/src", folder));
    writenew (print ("%s/lem.em", folder),
              print ("#![package(\"%s\", \"0.1.0\")]\n", name));
    writenew (print ("%s/src/main.em", folder),
              "extern \"C\" {\n    fn puts(text: *const u8) -> i32;\n}\n\n"
              "fn main() {\n    #[unsafe(ffi)]\n"
              "    puts(\"Hello from LEM\\0\" as *const u8);\n}\n");

    if (access (print ("%s/.gitignore", folder), F_OK))
        writenew (print ("%s/.gitignore", folder), "/build/\n");
}

/* The manifest.  */

/* Return the text N of the manifest, or fail.  */
static const char *
textarg (node_t n)
{
    if (N (n)->kind != n_text)
        fail (N (n)->pos, "a text is expected");

    return textof (N (n)->a);
}

/* Read the manifest at PATH in FOLDER.  ISMAIN is false for dependencies.  */
static void
manifest (const char *folder, bool ismain, int depth)
{
    char *path = print ("%s/lem.em", folder);
    uint32_t f = fileopen (path);
    list_t attrs;

    push (&probes, path);

    if (!f)
        die ("there is no %s; `lem init` makes one", path);

    if (countof (parse (f, &attrs)))
        fail (files.at[f].base, "the manifest only has inner attributes");

    each (a, attrs)
    {
        const tree_t *x = N (a);
        const char *name = textof (x->a);

        if (!strcmp (name, "package"))
        {
            if (countof (x->b) != 2)
                fail (x->pos, "write `package(\"name\", \"version\")`");

            if (ismain)
                p.name = textarg (itemof (x->b, 0));
        }
        else if (!strcmp (name, "depend"))
            each (y, x->b)
            {
                if (N (y)->kind != n_set || N (N (y)->a)->kind != n_name)
                    fail (N (y)->pos, "write `depend(name = \"folder\")`");

                const char *to = textarg (N (y)->b);
                char *where = *to == '/' ? print ("%s", to)
                                         : print ("%s/%s", folder, to);

                if (depth > 32)
                    fail (N (y)->pos, "packages depend on one another");

                manifest (where, false, depth + 1);
                rootadd (textof (N (N (y)->a)->a), print ("%s/src", where));
            }
        else if (!strcmp (name, "link"))
            each (y, x->b) push (&p.libraries, symof (textarg (y)));
        else if (strcmp (name, "enable") && strcmp (name, "disable")
                 && strcmp (name, "forbid"))
            fail (x->pos, "there is no attribute `%s` for a package", name);
    }

    if (ismain)
        p.feats = scoped (p.feats, attrs);
}

/* The state of the last build.  */

/* Add the file at PATH to K, also if it is missing.  */
static void
keyfile (lemkey_t *k, const char *path)
{
    size_t size = 0;
    char *bytes = readall (path, &size);

    keyadd (k, path, strlen (path));
    keynum (k, bytes ? size : UINT64_MAX);

    if (bytes)
        keyadd (k, bytes, size);

    free (bytes);
}

/* Return whether the program is there, and nothing that it was made of has
   changed.  The state is a key, and the paths of all files in it.  */
static bool
isfresh (void)
{
    size_t size;
    char *text = readall (p.state, &size);
    lemkey_t key = stamp, old;
    bool good = text && size > sizeof old && !access (p.output, X_OK);

    if (good)
    {
        memcpy (&old, text, sizeof old);

        for (const char *at = text + sizeof old; at < text + size;
             at += strlen (at) + 1)
            keyfile (&key, at);

        good = !memcmp (&key, &old, sizeof key);
    }

    free (text);

    return good;
}

/* Remember the files of this build.  */
static void
savestate (void)
{
    lemkey_t key = stamp;
    vec (char) text = { 0 };

    for (size_t i = 0; i < sizeof key; i++)
        push (&text, 0);

    for (uint32_t i = 0; i < probes.n; i++)
    {
        keyfile (&key, probes.at[i]);

        for (const char *c = probes.at[i];; c++)
        {
            push (&text, *c);

            if (!*c)
                break;
        }
    }

    memcpy (text.at, &key, sizeof key);
    writeall (p.state, text.at, text.n);
    free (text.at);
}

/* Commands.  */

/* Run test I of the program, and return whether it ended as it should.  TEXT
   gets what it printed.  */
static pid_t
starttest (uint32_t i, int *from)
{
    int ends[2];

    if (pipe2 (ends, O_CLOEXEC))
        die ("cannot make a pipe");

    pid_t pid = fork ();

    if (!pid)
    {
        char number[16];

        snprintf (number, sizeof number, "%u", i);
        dup2 (ends[1], 1);
        dup2 (ends[1], 2);
        execl (p.output, p.output, number, (char *)NULL);
        _exit (127);
    }

    if (pid < 0)
        die ("cannot start a program");

    close (ends[1]);
    *from = ends[0];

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

/* Run all tests, several at once.  */
static int
runtests (const nums_t *tests)
{
    uint32_t bad = 0;

    for (uint32_t first = 0; first < tests->n; first += options.jobs)
    {
        uint32_t n = tests->n - first;

        if (n > options.jobs)
            n = options.jobs;

        pid_t pids[n];
        int from[n];

        for (uint32_t i = 0; i < n; i++)
            pids[i] = starttest (first + i, from + i);

        for (uint32_t i = 0; i < n; i++)
        {
            inst_t f = tests->at[first + i];
            char text[4096];
            size_t have = 0;
            int status;

            for (ssize_t got;
                 (got = read (from[i], text + have, sizeof text - have)) > 0;)
            {
                have += got;

                /* The rest is read, but not shown.  */
                if (have == sizeof text)
                    have--;
            }

            close (from[i]);
            waitpid (pids[i], &status, 0);

            bool stopped = WIFSIGNALED (status) && WTERMSIG (status) == SIGABRT;
            bool good = ispanic (F (f)->decl)
                            ? stopped
                            : WIFEXITED (status) && !WEXITSTATUS (status);

            printf ("%s %s\n", good ? "ok    " : "FAILED", F (f)->name);

            if (!good)
                printf ("%.*s", (int)have, text);

            bad += !good;
        }
    }

    printf ("%u passed, %u failed\n", tests->n - bad, bad);

    return bad != 0;
}

/* Replace this process by the program.  */
static void
runprogram (void)
{
    char **args = calloc (options.jobs + 1024, sizeof *args);
    char *path
        = strchr (p.output, '/') ? (char *)p.output : print ("./%s", p.output);
    int n = 0;

    args[n++] = path;

    for (char **x = p.rest; x && *x && n < 1000; x++)
        args[n++] = *x;

    fflush (stdout);
    execv (path, args);
    die ("cannot run %s: %s", path, strerror (errno));
}

/* Check all declarations that are there, and return the program or its
   tests.  */
static nums_t
checkall (decl_t root)
{
    nums_t roots = { 0 };
    bool istest = options.istest;

    for (decl_t d = 1; d < decls.n; d++)
    {
        trap_t t;

        if (!trapped (&t))
        {
            untrap (&t);
            continue;
        }

        checkdecl (d);

        declinfo_t *i = D (d);
        bool ismain = !istest && i->kind == n_fn && i->mod == root
                      && !strcmp (textof (i->name), "main") && !i->impl;
        node_t test = istest && i->kind == n_fn ? attrof (i->attrs, "test") : 0;

        if (ismain || test)
        {
            const tree_t *x = N (i->node);
            uint32_t pos = x->pos;

            if (countof (i->generics) || countof (x->c))
                fail (pos, "this function has no parameters");

            inst_t f = instof (d, 0, 0);
            type_t r = F (f)->result;

            if (r != ty_unit && r != ty_never && (r != ty_i32 || test))
                fail (pos, "this function returns nothing%s",
                      test ? "" : ", or an i32");

            if (!test || !p.filter || strstr (F (f)->name, p.filter))
                push (&roots, f);
        }

        /* Others may call an exported function.  */
        if (i->kind == n_fn && attrof (i->attrs, "export")
            && !countof (i->generics))
            push (&roots, instof (d, 0, 0));

        untrap (&t);
    }

    /* The functions that these need with their types, and what those need.  */
    for (inst_t i = 1; i < insts.n; i++)
    {
        trap_t t;

        if (trapped (&t) && !F (i)->isextern)
            ensure (i, st_done);

        untrap (&t);
    }

    /* The program comes first.  */
    for (uint32_t i = 0; i < roots.n; i++)
        if (!strcmp (textof (D (F (roots.at[i])->decl)->name), "main"))
        {
            uint32_t first = roots.at[0];

            roots.at[0] = roots.at[i];
            roots.at[i] = first;
        }

    return roots;
}

/* Compile, and do what the command asks for then.  */
static void *
compile (void *data)
{
    (void)data;

    const char *command = p.command;
    bool ischeck = !strcmp (command, "check"), isfile = p.file;
    const char *mode = options.isrelease ? "release" : "debug";
    double start = now ();

    options.istest = !strcmp (command, "test");
    startall ();
    setstamp ();
    cachedir = "build/cache";

    char *main;
    trap_t t;

    if (!trapped (&t))
    {
        p.status = 1;
        return NULL;
    }

    if (isfile)
    {
        const char *slash = strrchr (p.file, '/');
        const char *name = slash ? slash + 1 : p.file;
        const char *dot = strrchr (name, '.');

        if (!dot || strcmp (dot, ".em"))
            die ("%s is no .em file", p.file);

        p.name = print ("%.*s", (int)(dot - name), name);
        main = print ("%s", p.file);
    }
    else
    {
        manifest (".", true, 0);

        if (!p.name)
            die ("lem.em needs `#![package(\"name\", \"version\")]`");

        main = "src/main.em";

        if (access (main, R_OK))
            main = "src/lib.em";
    }

    p.output = options.output ? options.output
                              : print ("build/%s/%s%s", mode, p.name,
                                       options.istest ? ".test" : "");
    p.state = print ("build/%s/%s%s.state", mode, p.name,
                     options.istest ? ".test" : "");
    makefolder (cachedir);
    makefolder (print ("build/%s", mode));
    keyadd (&stamp, main, strlen (main));

    bool isshown = options.isdumped || options.isllvm || options.ischecks;

    if (!ischeck && !options.istest && !isshown && isfresh ())
    {
        if (options.istimed)
            fprintf (stderr, "%8.2f ms  nothing has changed\n", now () - start);

        if (!strcmp (command, "run"))
            runprogram ();

        return NULL;
    }

    double ready = now ();
    decl_t root = load (main, p.feats);

    if (!isfile && (ischeck || options.istest))
        loadall (root);

    double read = now ();
    nums_t roots = checkall (root);

    proveclose ();

    double checked = now ();

    if (options.istimed)
    {
        uint64_t bytes = 0, lines = 0;

        for (uint32_t i = 1; i < files.n; i++)
        {
            bytes += files.at[i].size;

            for (uint32_t k = 0; k < files.at[i].size; k++)
                lines += files.at[i].text[k] == '\n';
        }

        fprintf (stderr,
                 "%8.2f ms  start\n%8.2f ms  reading %" PRIu64
                 " lines, %" PRIu64 " KB\n%8.2f ms  checking %u functions\n"
                 "             %u checks: %u proven by ranges, %u by Z3, "
                 "%u left; %u answers from the cache\n",
                 ready - start, read - ready, lines, bytes / 1024,
                 checked - read, insts.n ? insts.n - 1 : 0, proofs.all,
                 proofs.byrange, proofs.byz3, proofs.left, proofs.fromcache);
    }

    if (ischeck)
    {
        effects ();

        if (options.isdumped)
            for (inst_t i = 1; i < insts.n; i++)
                if (F (i)->state == st_done && F (i)->mir)
                    dump (i);
    }

    bool isprogram
        = roots.n
          && (options.istest
              || !strcmp (textof (D (F (roots.at[0])->decl)->name), "main"));

    if (!ischeck && !errors)
    {
        if (options.istest && !roots.n)
        {
            printf ("there are no tests\n");
            return NULL;
        }

        if (!isprogram)
            die ("%s has no function `main`", main);

        if (build (roots.at, roots.n, p.output, &p.libraries)
            && !options.istest)
            savestate ();
        else if (!options.istest)
            p.status = 1;
    }

    if (options.istimed)
    {
        struct rusage use;

        getrusage (RUSAGE_SELF, &use);
        fprintf (stderr, "%8.2f ms  in all, with %ld MB\n", now () - start,
                 use.ru_maxrss / 1024);
    }

    untrap (&t);

    if (errors)
    {
        fprintf (stderr, "%u error%s\n", errors, errors == 1 ? "" : "s");
        p.status = 1;
    }
    else if (options.istest)
        p.status = runtests (&roots);
    else if (!p.status && !strcmp (command, "run"))
        runprogram ();

    return NULL;
}

/* Remove what is in the folder PATH, and the folder.  */
static int
removefolder (const char *path)
{
    pid_t pid = fork ();
    int status = 1;

    if (!pid)
    {
        execlp ("rm", "rm", "-rf", "--", path, (char *)NULL);
        _exit (127);
    }

    if (pid > 0)
        waitpid (pid, &status, 0);

    return status != 0;
}

/* Read the command line.  */
static void
readargs (int argc, char **argv)
{
    if (argc < 2 || *argv[1] == '-')
    {
        fputs (usage, argc < 2 || !strcmp (argv[1], "-h") ? stdout : stderr);
        exit (argc > 1 && strcmp (argv[1], "-h"));
    }

    p.command = argv[1];

    for (int i = 2; i < argc; i++)
    {
        const char *x = argv[i];

        if (!strcmp (x, "--"))
        {
            p.rest = argv + i + 1;
            return;
        }

        if (*x != '-')
        {
            if (p.file)
                die ("there are two names: %s and %s", p.file, x);

            p.file = x;
            continue;
        }

        if (strlen (x) != 2)
            die ("there is no flag %s; `lem -h` lists them", x);

        bool hasvalue = strchr ("ojf", x[1]);

        if (hasvalue && i + 1 == argc)
            die ("%s needs a value", x);

        switch (x[1])
        {
        case 'r':
            options.isrelease = true;
            break;
        case 'o':
            options.output = argv[++i];
            break;
        case 'j':
            options.jobs = atoi (argv[++i]);
            break;
        case 'f':
            p.filter = argv[++i];
            break;
        case 'c':
            options.ischecks = true;
            break;
        case 't':
            options.istimed = true;
            break;
        case 'm':
            options.isdumped = true;
            break;
        case 'l':
            options.isllvm = true;
            options.jobs = 1;
            break;
        default:
            die ("there is no flag %s; `lem -h` lists them", x);
        }
    }
}

int
main (int argc, char **argv)
{
    cpu_set_t mine;

    readargs (argc, argv);

    if (!options.jobs || options.jobs > 256)
        options.jobs
            = sched_getaffinity (0, sizeof mine, &mine) ? 1 : CPU_COUNT (&mine);

    if (!strcmp (p.command, "new"))
    {
        if (!p.file)
            die ("`lem new` needs a name");

        const char *slash = strrchr (p.file, '/');

        newpackage (p.file, slash ? slash + 1 : p.file);
        return 0;
    }

    if (!strcmp (p.command, "init"))
    {
        char path[4096];

        if (!getcwd (path, sizeof path))
            die ("cannot find this folder");

        newpackage (".", strrchr (path, '/') + 1);
        return 0;
    }

    if (!strcmp (p.command, "clean"))
        return removefolder ("build");

    if (strcmp (p.command, "build") && strcmp (p.command, "run")
        && strcmp (p.command, "check") && strcmp (p.command, "test"))
        die ("there is no command `%s`; `lem -h` lists them", p.command);

    /* Trees can be deep, and each level of a tree is a call.  */
    pthread_t thread;
    pthread_attr_t how;

    pthread_attr_init (&how);
    pthread_attr_setstacksize (&how, (size_t)512 << 20);

    if (pthread_create (&thread, &how, compile, NULL))
        die ("cannot start a thread");

    pthread_join (thread, NULL);

    return p.status;
}
