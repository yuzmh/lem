/* main.c - The commands.

   Part of the LEM project, under the MIT License.
   SPDX-License-Identifier: MIT.  */

#include "tool/tool.h"
#include <errno.h>
#include <pthread.h>
#include <sched.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/resource.h>
#include <sys/wait.h>
#include <unistd.h>

struct options options;

/* The commands, with the flags that each knows.  */
static const struct command
{
    const char *name, *usage, *what, *flags;
} commands[] = {
    { "new", "NAME", "make a cask", "lwq" },
    { "init", "", "make a cask in this folder", "lwq" },
    { "build", "[FILE]", "build a cask, or one file", "koplaiusbdgjctvqwnxr" },
    { "run", "[FILE] [-- ARGUMENTS]", "build and run it",
      "koplaiusbdgjctvqwnxre" },
    { "check", "[FILE]", "only look for errors", "kaiusdjctvqwmnx" },
    { "test", "[FILE]", "run the functions with #[test]",
      "kolaiusbdgjctvqwfnxre" },
    { "bench", "[FILE]", "measure the functions with #[bench]",
      "kolaiusdgjctvqwfnxre" },
    { "clean", "", "remove " outside " and " hidden, "q" },
    { "update", "", "take the newest versions of casks from Git", "q" },
    { "tree", "", "show the casks that this one needs", "q" },
    { "targets", "[TEXT]", "list what programs can be built for", "" },
    { "cpus", "[TARGET]", "list the processors of a target", "" },
    { "features", "[TARGET]", "list what they can have, and mark what is used",
      "aius" },
    { "version", "", "print the version", "" },
    { "help", "[COMMAND]", "explain a command", "" },
};

static const struct flag
{
    char letter;
    const char *usage, *what;
} flags[] = {
    { 'k', "-k NAME", "only this cask of the workspace" },
    { 'o', "-o:PROFILE", "none, min, size, fast or max" },
    { 'p', "-p PATH", "where the result goes" },
    { 'l', "-l:LTO", "none, thin or full: what the linker optimizes" },
    { 'a', "-a CPU", "the processor, such as native or x86-64-v3" },
    { 'i', "-i FEATURES", "use these too, such as avx2,bmi2" },
    { 'u', "-u FEATURES", "do not use these" },
    { 's', "-s:KEY=VALUE", "a setting of the machine; see below" },
    { 'x', "-x TARGET", "build for it, such as linux/aarch64-gnu" },
    { 'r', "-r FOLDER", "where the system of the target is" },
    { 'e', "-e PROGRAM", "what runs programs of the target" },
    { 'b', "-b:KIND", "exe, dyn, lib, obj, asm, llvm or mir" },
    { 'd', "-d:NAME=VALUE", "a value for #[when(...)]" },
    { 'g', "-g", "with information for debuggers" },
    { 'n', "-n", "without `core`" },
    { 'f', "-f TEXT", "only those with TEXT in their name" },
    { 'j', "-j N", "use N threads" },
    { 'c', "-c", "show the checks that stay for run time" },
    { 't', "-t", "show how long each step takes" },
    { 'w', "-w", "warnings are errors" },
    { 'v', "-v", "say more" },
    { 'q', "-q", "say less" },
    { 'm', "-m", "print MIR before its passes" },
};

#define countin(x) (sizeof (x) / sizeof *(x))

/* What the command line says.  */
static struct
{
    const struct command *command;
    const char *file, *filter, *path, *target;
    const char *only;   /* The cask that -k names.  */
    const cask_t *cask; /* The one to work on, or NULL for a file.  */
    bool isone;         /* It is the only one.  */
    double start;
    struct machine machine;
    char **rest; /* The arguments for the program.  */
    int level, lto, output;
    bool islibrary, ismir;
    int status;
} p = { .level = -1, .lto = -1, .output = -1 };

/* Return whether the command is NAME.  */
static bool
is (const char *name)
{
    return !strcmp (p.command->name, name);
}

/* Replace this process by the program at PATH.  */
static void
runprogram (const char *path)
{
    char full[4096];
    size_t n = 0;

    while (p.rest && p.rest[n])
        n++;

    char **args = calloc (n + mostwords + 2, sizeof *args);

    if (!args)
        die ("there is no memory");

    int k = addrunner (args);

    args[k] = realpath (path, full) ? full : (char *)path;
    goback ();

    if (n)
        memcpy (args + k + 1, p.rest, n * sizeof *args);

    fflush (stdout);
    execvp (args[0], args);
    die ("cannot run %s: %s%s", args[0], strerror (errno),
         target.ishost ? "" : "; -e names what runs it");
}

/* Take what X says of the machine, where nothing did before.  */
static void
takemachine (const struct machine *x)
{
    for (const struct setting *s = settings; s->key; s++)
        if (!*valueat (s))
            *valueat (s) = *(const char *const *)((const char *)x + s->at);
}

/* Set the target that the command line or the cask X asks for.  */
static void
findtarget (const cask_t *x)
{
    const char *name = p.target         ? p.target
                       : x && x->target ? x->target
                                        : LEM_HOST;

    machine = p.machine;
    settarget (name);

    for (uint32_t i = 0; x && i < x->goals.n; i++)
    {
        const struct goal *y = x->goals.at + i;

        if (strcmp (y->name, target.name))
            continue;

        takemachine (&y->machine);
        options.root = options.root ? options.root : y->root;
        options.runner = options.runner ? options.runner : y->run;
    }
}

/* Print the processors or the features of the target that is asked for.  */
static void
listcpus (void)
{
    p.target = p.file;
    findtarget (NULL);
    settarget (target.name);
    cpulist (is ("cpus"));
}

/* Take what the cask X and the command line say of the options.  */
static void
setoptions (const cask_t *x)
{
    findtarget (x);

    int usual = is ("build") || is ("bench") ? l_fast
                : x && x->level >= 0         ? x->level
                                             : l_min;
    static const struct profile plain[l_max + 1]
        = { [l_size] = { .lto = lto_thin },
            [l_fast] = { .lto = lto_thin },
            [l_max] = { .lto = lto_full, .machine = { .cpu = "native" } } };

    options.level = p.level >= 0 ? p.level : usual;

    const struct profile *y = (x ? x->profiles : plain) + options.level;

    options.lto = p.lto >= 0 ? p.lto : y->lto;
    options.isdebug |= y->isdebug;
    options.output = p.output >= 0 ? p.output : p.islibrary ? out_lib : out_exe;

    bool isset = machine.cpu;

    takemachine (&y->machine);

    if (machine.cpu && !strcmp (machine.cpu, "native") && !target.ishost)
    {
        if (isset)
            die ("`native` is the processor of this computer, and not of %s",
                 target.name);

        /* The profile `max` only means it where it can.  */
        machine.cpu = NULL;
    }

    /* Some settings change what the target is.  */
    settarget (target.name);
    sizewords ();

    if (options.run != run_main && !target.haslibc && !is ("check"))
        die ("%s has nothing to run tests with", target.name);

    /* Without passes there is nothing for the linker to finish, and others
       cannot read what is not finished.  */
    if (options.level <= l_min || options.output > out_dyn)
        options.lto = lto_none;

    if (options.output != out_exe && !is ("build"))
        die ("`%s` needs a program; leave out -b", p.command->name);
}

/* Return where the build called NAME goes.  */
static const char *
outputpath (const char *name)
{
    static const char *const forms[]
        = { "%s", "lib%s.so", "lib%s.a", "%s.o", "%s.s", "%s.ll", "%s.mir" };
    const char *form = forms[options.output];
    bool isexe = options.output == out_exe, isdyn = options.output == out_dyn;
    char *folder = print (outside "/%s/%s", levels[options.level],
                          target.ishost ? "" : target.name);

    /* One folder for each target, as `linux-aarch64-gnu`.  */
    if (!target.ishost)
        *strrchr (folder, '/') = '-';
    else
        folder[strlen (folder) - 1] = 0;

    if (target.format == f_coff && (isexe || isdyn))
        form = isexe ? "%s.exe" : "%s.dll";
    else if (target.format == f_macho && isdyn)
        form = "lib%s.dylib";
    else if (target.format == f_wasm && (isexe || isdyn))
        form = "%s.wasm";

    if (p.path)
        return p.path;

    makefolder (folder);

    char file[4096];

#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wformat-nonliteral"
    snprintf (file, sizeof file, form,
              print ("%s%s", name,
                     options.run == run_test    ? ".test"
                     : options.run == run_bench ? ".bench"
                                                : ""));
#pragma GCC diagnostic pop

    return print ("%s/%s", folder, file);
}

/* Print how long all took up to now, and what was found.  */
static void
showtimes (double start, double ready, double read, double checked)
{
    uint64_t bytes = 0, lines = 0;

    for (uint32_t i = 1; i < files.n; i++)
    {
        bytes += files.at[i].size;
        lines += files.at[i].lines.n - 1;
    }

    fprintf (stderr,
             "%8.2f ms  start\n%8.2f ms  reading %" PRIu64 " lines, %" PRIu64
             " KB\n%8.2f ms  checking %u functions\n"
             "             %u checks: %u proven by ranges, %u by Z3, "
             "%u left; %u answers from the cache\n",
             ready - start, read - ready, lines, bytes / 1024, checked - read,
             insts.n ? insts.n - 1 : 0, proofs.all, proofs.byrange, proofs.byz3,
             proofs.left, proofs.fromcache);
}

/* Compile, and do what the command asks for then.  */
static void *
compile (void *data)
{
    (void)data;

    double start = p.start;
    bool ischeck = is ("check");
    const cask_t *cask = p.cask;
    const char *main, *name;
    trap_t t;

    if (!trapped (&t))
    {
        p.status = 1;
        return NULL;
    }

    feats_t feats = { f_default, 0, u_warn };

    if (!cask)
    {
        const char *slash = strrchr (p.file, '/');
        const char *last = slash ? slash + 1 : p.file,
                   *dot = strrchr (last, '.');

        if (!dot || strcmp (dot, ".em"))
            die ("%s is no .em file", p.file);

        name = print ("%.*s", (int)(dot - last), last);
        main = p.file;
        setoptions (NULL);
    }
    else
    {
        main = joined (cask->folder, "src/main.em");
        name = cask->name;
        feats = cask->feats;

        if (access (main, R_OK))
        {
            main = joined (cask->folder, "src/lib.em");
            p.islibrary = is ("build");
        }

        setoptions (cask);
    }

    cacheopen (hidden);
    setstamp ();
    keyadd (&stamp, main, strlen (main));

    const char *path = ischeck ? "" : outputpath (name);
    bool isshown = options.output > out_obj || options.ischecks || p.ismir;

    if (is ("build") || is ("run"))
        if (!isshown && isfresh (path))
        {
            if (options.istimed)
                fprintf (stderr, "%8.2f ms  nothing has changed\n",
                         now () - start);

            if (is ("run"))
                runprogram (path);

            return NULL;
        }

    if (cask)
        openlock ();

    addcore (cask, false);

    if (cask)
    {
        adddepends (cask, false);
        closelock (!cask->work);
    }

    double ready = now ();
    decl_t root = load (main, NULL, feats, cask);

    if (cask && (ischeck || options.run == run_test))
        loadmore (cask, "test", root);

    if (cask && (ischeck || options.run == run_bench))
        loadmore (cask, "bench", root);

    double read = now ();
    nums_t roots = checkall (root, p.filter);

    proveclose ();

    double checked = now ();

    if (options.istimed)
        showtimes (start, ready, read, checked);

    if (ischeck)
        effects ();

    if (p.ismir)
        for (inst_t i = 1; i < insts.n; i++)
            if (F (i)->state == st_done && F (i)->mir)
                dump (i);

    if (options.isstrict && warnings)
        errors += warnings;

    if (!ischeck && !errors)
    {
        static const nums_t none;
        bool ismain
            = roots.n
              && !strcmp (textof (D (F (roots.at[0])->decl)->name), "main");

        if (options.run != run_main && !roots.n)
        {
            printf ("there are no functions with #[%s]\n",
                    options.run == run_test ? "test" : "bench");
            return NULL;
        }

        if (options.output == out_exe && options.run == run_main && !ismain
            && target.haslibc)
            die ("%s has no function `main`", main);

        /* Its code is in the programs that use it.  */
        if (p.islibrary && !p.isone && !roots.n)
            return NULL;

        if (options.output != out_exe && !roots.n)
            die ("%s exports nothing; write #[export] before a function", main);

        if (!build (roots.at, roots.n, path, cask ? &cask->libraries : &none))
            p.status = 1;
        else if (options.run == run_main && options.output < out_asm)
            savestate (path);

        cacheclean ();
    }

    if (options.istimed)
    {
        struct rusage use;

        getrusage (RUSAGE_SELF, &use);
        fprintf (stderr, "%8.2f ms  in all, with %ld MB\n", now () - start,
                 use.ru_maxrss / 1024);
    }

    untrap (&t);

    if (errors || warnings)
        fprintf (stderr, "%u error%s, %u warning%s\n", errors,
                 errors == 1 ? "" : "s", warnings, warnings == 1 ? "" : "s");

    if (errors)
        p.status = 1;

    if (p.status || ischeck)
        return NULL;

    /* Tests find their files beside the cask.  */
    char full[4096];

    if (cask && options.run != run_main && realpath (path, full))
    {
        path = full;

        if (chdir (cask->folder))
            die ("cannot go to %s", cask->folder);
    }

    if (options.run == run_test)
        p.status = runtests (path, &roots);
    else if (options.run == run_bench)
        p.status = runbenches (path, &roots);
    else if (is ("run"))
        runprogram (path);
    else if (options.istold)
        fprintf (stderr, "made %s\n", path);

    return NULL;
}

/* The command line.  */

/* Print what the command C does, or a list of all.  */
static void
help (const struct command *c)
{
    if (!c)
    {
        printf ("lem " LEM_VERSION "\n\n");

        for (size_t i = 0; i < countin (commands); i++)
        {
            const struct command *x = commands + i;

            printf ("  lem %-8s%-10s%s\n", x->name,
                    strlen (x->usage) > 9 ? "[FILE]" : x->usage, x->what);
        }

        printf ("\n`lem help COMMAND` lists the flags of a command.  The first "
                "letters are enough\nwhere only one command begins with them, "
                "and b, c, r and t are build, check, run\nand test.\n");

        return;
    }

    printf ("lem %s %s\n\n  %s\n", c->name, c->usage, c->what);

    if (*c->flags)
        printf ("\n");

    for (size_t i = 0; i < countin (flags); i++)
        if (strchr (c->flags, flags[i].letter))
        {
            bool isnew = !strcmp (c->name, "new") || !strcmp (c->name, "init");
            const char *other = !isnew                   ? NULL
                                : flags[i].letter == 'l' ? "make a library"
                                : flags[i].letter == 'w' ? "make a workspace"
                                                         : NULL;

            printf ("  %-16s%s\n",
                    other ? print ("-%c", flags[i].letter) : flags[i].usage,
                    other ? other : flags[i].what);
        }

    if (!strchr (c->flags, 's'))
        return;

    printf ("\nThe settings of -s, which `cask.lem` knows too:\n\n");

    for (const struct setting *s = settings; s->key; s++)
        printf ("  %-16s%s%s%s\n", s->key, s->choices ? s->choices : "",
                s->choices ? ": " : "", s->what);
}

/* Return the command that TEXT begins, or fail.  */
static const struct command *
findcommand (const char *text)
{
    static const char *const usual[] = { "build", "check", "run", "test" };
    const struct command *found = NULL;
    size_t n = strlen (text);

    for (size_t i = 0; n == 1 && i < countin (usual); i++)
        if (*usual[i] == *text)
            text = usual[i], n = strlen (text);

    for (size_t i = 0; i < countin (commands); i++)
    {
        const struct command *c = commands + i;

        if (!strcmp (c->name, text))
            return c;

        if (strncmp (c->name, text, n))
            continue;

        if (found)
            die ("`%s` can be %s or %s", text, found->name, c->name);

        found = c;
    }

    if (!found || !n)
        die ("there is no command `%s`; `lem help` lists them", text);

    return found;
}

/* Return the number of VALUE in NAMES for the flag X, or fail.  */
static int
choice (const char *x, const char *value, const char *const *names, int n)
{
    int i = oneof (value, names, n);

    if (i >= 0)
        return i;

    char *all = "";

    for (int k = 0; k < n; k++)
        all = print ("%s%s%s", all, k ? ", " : "", names[k]);

    die ("%s takes one of: %s", x, all);
}

/* Read the flags and names behind the command.  */
static void
readflags (int argc, char **argv)
{
    static const char *const ltos[] = { "none", "thin", "full" };
    static const char *const outputs[]
        = { "exe", "dyn", "lib", "obj", "asm", "llvm", "mir" };

    for (int i = 2; i < argc; i++)
    {
        char *x = argv[i];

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

        /* A value stands behind a colon, or is the next argument.  */
        char *value = strchr (x, ':');

        if (value)
            *value++ = 0;

        if (strlen (x) != 2 || !strchr (p.command->flags, x[1]))
            die ("`lem %s` has no flag %s; `lem help %s` lists them",
                 p.command->name, x, p.command->name);

        bool isalone = strchr ("gnctwvqm", x[1])
                       || (x[1] == 'l' && !is ("build") && !is ("run")
                           && !is ("test") && !is ("bench"));

        if (!isalone && !value)
        {
            if (i + 1 == argc)
                die ("%s needs a value", x);

            value = argv[++i];
        }

        if (isalone && value)
            die ("%s takes no value", x);

        switch (x[1])
        {
        case 'o':
            p.level = choice (x, value, levels, l_max + 1);
            break;
        case 'p':
            p.path = value;
            break;
        case 'l':
            if (isalone)
                p.islibrary = true;
            else
                p.lto = choice (x, value, ltos, 3);
            break;
        case 'k':
            p.only = value;
            break;
        case 'x':
            p.target = value;
            break;
        case 'r':
            options.root = value;
            break;
        case 'e':
            options.runner = value;
            break;
        case 'a':
            p.machine.cpu = value;
            break;
        case 'i':
            p.machine.with = value;
            break;
        case 'u':
            p.machine.without = value;
            break;
        case 's':
        {
            char *sign = strchr (value, '=');

            if (sign)
                *sign = 0;

            if (!sign || !setmachine (&p.machine, value, sign + 1, 0))
                die ("-s needs a setting, such as -s:code=small; `lem help "
                     "build` lists them");
            break;
        }
        case 'b':
            p.output = choice (x, value, outputs, 7);
            break;
        case 'd':
        {
            char *sign = strchr (value, '=');

            if (sign)
                *sign = 0;

            push (&options.defines, symof (value));
            push (&options.defines, symof (sign ? sign + 1 : "true"));
            break;
        }
        case 'j':
            options.jobs = atoi (value);
            break;
        case 'f':
            p.filter = value;
            break;
        case 'g':
            options.isdebug = true;
            break;
        case 'n':
            options.isalone = true;
            break;
        case 'c':
            options.ischecks = true;
            break;
        case 't':
            options.istimed = true;
            break;
        case 'w':
            options.isstrict = true;
            break;
        case 'v':
            options.istold = true;
            break;
        case 'q':
            options.isquiet = true;
            break;
        case 'm':
            p.ismir = true;
            break;
        }
    }
}

/* Do what the command asks for with `p.cask`, and return the status.  */
static int
work (void)
{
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

typedef vec (const cask_t *) casks_t;

/* Return the casks that the command is for, from HERE: this one, or all if this
   is the workspace.  */
static casks_t
choose (const cask_t *here)
{
    const cask_t *w = here->work;
    casks_t all = { 0 };

    if (p.only)
    {
        const cask_t *x = w                              ? caskof (w, p.only)
                          : !strcmp (here->name, p.only) ? here
                                                         : NULL;

        if (!x)
            die ("there is no cask `%s` here", p.only);

        push (&all, x);

        return all;
    }

    if (here->name)
        push (&all, here);

    if (here != w)
        return all;

    for (uint32_t i = 0; i < w->members.n; i++)
    {
        const cask_t *x = readcask (w->members.at[i]);

        /* Two of one name would write the same program.  */
        caskof (w, x->name);
        push (&all, x);
    }

    if (!is ("run") || all.n < 2)
        return all;

    /* One of them can be run, if only one has a program.  */
    casks_t programs = { 0 };
    char *names = "";

    for (uint32_t i = 0; i < all.n; i++)
        if (!access (joined (all.at[i]->folder, "src/main.em"), R_OK))
        {
            push (&programs, all.at[i]);
            names
                = print ("%s%s%s", names, *names ? ", " : "", all.at[i]->name);
        }

    if (programs.n > 1)
        die ("-k names the cask to run: %s", names);

    return programs;
}

/* Do what the command asks for, from the cask HERE, and return the status.  */
static int
workall (const cask_t *here)
{
    trap_t t;

    if (!trapped (&t))
        return 1;

    casks_t all = choose (here);
    int bad = 0;

    if (!all.n)
        die ("there is no cask for this; `lem new NAME` makes one");

    p.path = fromuser (p.path);
    options.root = fromuser (options.root);
    p.machine.script = fromuser (p.machine.script);
    p.isone = all.n == 1;
    untrap (&t);

    if (p.isone)
    {
        p.cask = all.at[0];

        return work ();
    }

    if (p.path)
        die ("-p is for one cask, which -k can name");

    /* A process compiles one program, so each cask gets a new one.  */
    for (uint32_t i = 0; i < all.n; i++)
    {
        int status;

        if (options.run != run_main && !options.isquiet)
            printf ("%s%s:\n", i ? "\n" : "", all.at[i]->name);

        fflush (NULL);

        pid_t pid = fork ();

        if (pid < 0)
            die ("cannot start a process");

        if (!pid)
        {
            p.cask = all.at[i];
            p.start = now ();
            exit (work ());
        }

        waitpid (pid, &status, 0);
        bad |= !WIFEXITED (status) || WEXITSTATUS (status);
    }

    return bad;
}

/* Print all casks that those of HERE need.  */
static void
showtree (const cask_t *here)
{
    if (here->name)
        printtree (here, 0);

    for (uint32_t i = 0; here->work == here && i < here->members.n; i++)
        printtree (readcask (here->members.at[i]), 0);
}

/* Make what `lem new` or `lem init` asks for.  */
static void
makecask (void)
{
    char path[4096];
    bool iswork = options.isstrict;

    if (is ("new") && !p.file)
        die ("`lem new` needs a name");

    if (!getcwd (path, sizeof path))
        die ("cannot find this folder");

    const char *folder = is ("init") ? "." : p.file;
    const char *name = strrchr (is ("init") ? path : p.file, '/');

    name = name ? name + 1 : p.file;

    if (iswork)
        return newwork (folder);

    /* A cask in the folder of a workspace belongs to it.  */
    const cask_t *here = is ("init") ? NULL : findwork ();
    const cask_t *w = here ? here->work : NULL;

    goback ();
    newcask (folder, name, p.islibrary, w);

    if (w && realpath (folder, path))
        joinwork (findwork ()->work, path);
}

int
main (int argc, char **argv)
{
    cpu_set_t mine;

    if (argc < 2 || !strcmp (argv[1], "-h"))
        return help (NULL), 0;

    p.command = findcommand (argv[1]);
    readflags (argc, argv);

    if (!options.jobs || options.jobs > 256)
        options.jobs
            = sched_getaffinity (0, sizeof mine, &mine) ? 1 : CPU_COUNT (&mine);

    if (is ("help"))
        return help (p.file ? findcommand (p.file) : NULL), 0;

    if (is ("targets"))
        return printtargets (p.file), 0;

    if (is ("cpus") || is ("features"))
        return listcpus (), 0;

    if (is ("version"))
        return puts ("lem " LEM_VERSION), 0;

    options.run = is ("test") ? run_test : is ("bench") ? run_bench : run_main;

    trap_t t;

    if (!trapped (&t))
        return 1;

    p.start = now ();
    startall ();

    if (is ("new") || is ("init"))
        return makecask (), 0;

    const cask_t *here = p.file ? NULL : findwork ();

    if (is ("clean"))
        return !removefolder (outside) | !removefolder (hidden);

    if (!p.file && !here)
        die ("there is no cask.lem; `lem init` makes one");

    if (is ("update") || is ("tree"))
    {
        openlock ();

        if (is ("update"))
            updateall (here);
        else
            showtree (here);

        closelock (is ("update") || !here->work);

        return errors != 0;
    }

    untrap (&t);

    return here ? workall (here) : work ();
}
