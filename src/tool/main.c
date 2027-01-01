/* main.c - The commands.

   Part of the Melo project, under the MIT License.
   SPDX-License-Identifier: MIT.  */

#include "tool/tool.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

struct options options;

/* What this process works on.  */
static struct
{
    const cask_t *cask; /* Or NULL for a file.  */
    bool isone;         /* No other cask is built.  */
    bool islibrary;     /* It has no `main`.  */
    double start;
    int status;
} p;

/* Replace this process by the program at PATH.  */
static void
runprogram (const char *path)
{
    char full[4096];
    size_t n = 0;

    while (args.rest && args.rest[n])
        n++;

    char *all[mostwords + n + 2];
    int k = addrunner (all);

    all[k] = fullpath (path, full, sizeof full) ? full : (char *)path;
    goback ();

    all[k + 1 + n] = NULL;

    if (n)
        memcpy (all + k + 1, args.rest, n * sizeof *all);

    fflush (stdout);
    const char *why = runinstead (all);

    die ("cannot run %s: %s%s", all[0], why,
         target.ishost ? "" : "; -e names what runs it");
}

/* Take what X says of the machine, where nothing did before.  */
static void
takemachine (const struct machine *x)
{
    for (const struct setting *s = settings; s->key; s++)
        if (!*valueat (&machine, s))
            *valueat (&machine, s) = *valueat (x, s);
}

/* Set the target that the command line or the cask X asks for.  */
static void
findtarget (const cask_t *x)
{
    const char *name = args.target      ? args.target
                       : x && x->target ? x->target
                                        : MELO_HOST;

    machine = args.machine;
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

/* Show what a flag with the value `list` can take, and return whether there is
   one.  */
static bool
showlist (void)
{
    struct machine *m = &args.machine;
    const char **asked = m->cpu && !strcmp (m->cpu, "list")     ? &m->cpu
                         : m->with && !strcmp (m->with, "list") ? &m->with
                         : m->without && !strcmp (m->without, "list")
                             ? &m->without
                             : NULL;

    if (args.target && !strcmp (args.target, "list"))
        printtargets ();
    else if (args.issettings)
        for (const struct setting *s = settings; s->key; s++)
            printf ("%-10s%s%s%s\n", s->key, s->what, s->choices ? ": " : "",
                    s->choices ? s->choices : "");
    else if (asked)
    {
        *asked = NULL;
        findtarget (NULL);
        settarget (target.name);
        cpulist (asked == &m->cpu);
    }
    else
        return false;

    return true;
}

/* Take what the cask X and the command line say of the options.  */
static void
setoptions (const cask_t *x)
{
    findtarget (x);

    int usual = args.command == c_build || args.command == c_bench ? l_max
                : x && x->level >= 0                               ? x->level
                                                                   : l_dev;

    options.level = args.level >= 0 ? args.level : usual;

    static const struct profile plain;
    const struct profile *y = x ? x->profiles + options.level : &plain;

    options.lto = args.lto >= 0 ? args.lto : y->lto;
    options.isdebug |= y->isdebug;
    options.output = args.output >= 0                         ? args.output
                     : args.command == c_check && !args.ismir ? out_none
                     : p.islibrary                            ? out_lib
                                                              : out_exe;

    bool isset = machine.cpu;

    takemachine (&y->machine);

    if (machine.cpu && !strcmp (machine.cpu, "native") && !target.ishost)
    {
        if (isset)
            die ("`native` is the processor of this computer, and not of %s",
                 target.name);

        /* A profile only means it for this computer.  */
        machine.cpu = NULL;
    }

    /* Some settings change what the target is.  */
    settarget (target.name);
    sizewords ();

    if (options.run != run_main && !target.haslibc && args.command != c_check)
        die ("%s has nothing to run tests with", target.name);

    /* Without passes there is nothing for the linker to finish, and others
       cannot read what is not finished.  */
    if (options.level <= l_dev || options.output > out_dyn)
        options.lto = lto_none;
}

/* Return where the build called NAME goes.  */
static const char *
outputpath (const char *name)
{
    /* What stands before and behind the name of each kind.  */
    static const char *const forms[][2]
        = { { "", "" },   { "lib", ".so" }, { "lib", ".a" }, { "", ".o" },
            { "", ".s" }, { "", ".ll" },    { "", ".mir" } };
    const char *before = forms[options.output][0];
    const char *behind = forms[options.output][1];
    bool isexe = options.output == out_exe, isdyn = options.output == out_dyn;

    if (args.path)
        return args.path;

    if (target.format == f_coff && (isexe || isdyn))
        behind = isexe ? ".exe" : ".dll", before = "";
    else if (target.format == f_macho && isdyn)
        behind = ".dylib";
    else if (target.format == f_wasm && (isexe || isdyn))
        behind = ".wasm", before = "";

    /* One folder for each target, as `linux-aarch64-gnu`.  */
    const char *folder = print (outside "/%s", levels[options.level]);

    if (!target.ishost)
        folder = print ("%s/%s-%s%s%s", folder, target.os, target.arch,
                        *target.abi ? "-" : "", target.abi);

    makefolder (folder);

    return print ("%s/%s%s%s%s", folder, before, name,
                  options.run == run_test    ? ".test"
                  : options.run == run_bench ? ".bench"
                                             : "",
                  behind);
}

/* Print how long all took up to now, and what was found.  */
static void
showtimes (double ready, double read, double checked)
{
    uint64_t bytes = 0, lines = 0;

    for (uint32_t i = 2; i < files.n; i++)
    {
        bytes += files.at[i].size;
        lines += files.at[i].lines.n - 1;
    }

    fprintf (stderr,
             "%8.2f ms  start\n%8.2f ms  reading %" PRIu64 " lines, %" PRIu64
             " KB\n%8.2f ms  checking %u functions\n"
             "             %u checks: %u proven by ranges, %u by Z3, "
             "%u left; %u answers from the cache\n",
             ready - p.start, read - ready, lines, bytes / 1024, checked - read,
             insts.n ? insts.n - 1 : 0, proofs.all, proofs.byrange, proofs.byz3,
             proofs.left, proofs.fromcache);
}

/* Compile, and do what the command asks for then.  */
static void *
compile (void *data)
{
    (void)data;

    bool ischeck = args.command == c_check;
    const cask_t *cask = p.cask;
    const char *main, *name;
    trap_t t;

    if (!trapped (&t))
    {
        p.status = 1;
        return NULL;
    }

    feats_t feats = { f_default, 0, false };

    if (!cask)
    {
        const char *last = tailof (args.file), *dot = strrchr (last, '.');

        if (!dot || strcmp (dot, ".me"))
            die ("%s is no .me file", args.file);

        name = print ("%.*s", (int)(dot - last), last);
        main = args.file;
        setoptions (NULL);
    }
    else
    {
        main = joined (cask->folder, "src/main.me");
        name = textof (cask->name);
        feats = cask->feats;

        if (!exists (main))
        {
            main = joined (cask->folder, "src/lib.me");
            p.islibrary = args.command == c_build;
        }

        setoptions (cask);
    }

    cacheopen (cachepath);
    setstamp ();

    /* What is in the file with the standard casks depends on these.  */
    melokey_t base = stamp;

    keytext (&base, stdfolder ());

    keyadd (&stamp, main, strlen (main));

    const char *path = ischeck ? "" : outputpath (name);
    bool isshown = options.output > out_obj || options.ischecks || args.ismir;

    if (args.command == c_build || args.command == c_run)
        if (!isshown && isfresh (path, withlib (cask, stamp, base)))
        {
            if (options.istimed)
                fprintf (stderr, "%8.2f ms  nothing has changed\n",
                         now () - p.start);

            if (args.command == c_run)
                runprogram (path);

            return NULL;
        }

    bool iscore = cask && cask->name == name_core;

    p.cask = cask = addstandards (cask, base);

    if (cask)
    {
        adddepends (cask, false);
        closelock (!cask->work);
    }

    double ready = now ();
    decl_t root = load (main, NULL, feats, cask);

    /* Only the tests of `core` use `std`.  */
    if (iscore)
        addstandard (cask, false);

    if (cask && (ischeck || options.run == run_test))
        loadmore (cask, "test", root);

    if (cask && (ischeck || options.run == run_bench))
        loadmore (cask, "bench", root);

    double read = now ();
    nums_t roots = checkall (root, args.filter);

    proveclose ();

    double checked = now ();

    if (options.istimed)
        showtimes (ready, read, checked);

    if (ischeck)
        effects ();

    if (args.ismir)
        for (inst_t i = 1; i < insts.n; i++)
            if (F (i)->state == st_done && F (i)->mir)
                dump (i);

    if (options.isstrict && warnings)
        errors += warnings;

    if (!ischeck && !errors)
    {
        static const nums_t none;

        if (options.run != run_main && !roots.n)
        {
            printf ("there are no functions with #[%s]\n",
                    options.run == run_test ? "test" : "bench");
            return NULL;
        }

        if (options.output == out_exe && !isprogram (roots.at, roots.n)
            && target.haslibc)
            die ("%s has no function `main`", main);

        /* Its code is in the programs that use it.  */
        if (p.islibrary && !p.isone && !roots.n)
            return NULL;

        if (options.output != out_exe && !roots.n)
            die ("%s exposes nothing; write #[expose] before a function", main);

        if (!build (roots.at, roots.n, path, cask ? &cask->libraries : &none))
            p.status = 1;
        else if (options.run == run_main && options.output < out_asm)
        {
            /* Somebody else may write the program as well.  */
            push (&probes, path);
            savestate (path, withlib (cask, stamp, base), 0);
        }

        cacheclean ();
    }

    if (options.istimed)
    {
        fprintf (stderr, "%8.2f ms  in all, with %ld MB\n", now () - p.start,
                 peakmemory () / 1024);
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

    if (cask && options.run != run_main && fullpath (path, full, sizeof full))
    {
        path = full;

        if (!gofolder (cask->folder))
            die ("cannot go to %s", cask->folder);
    }

    if (options.run == run_test)
        p.status = runtests (path, &roots);
    else if (options.run == run_bench)
        p.status = runbenches (path, &roots);
    else if (args.command == c_run)
        runprogram (path);

    return NULL;
}

/* Do what the command asks for with `p.cask`, and return the status.  */
static int
work (void)
{
    /* Trees can be deep, and each level of a tree is a call.  */
    if (!onthreads (1, (size_t)512 << 20, compile))
        die ("cannot start a thread");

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

    if (args.only)
    {
        const cask_t *x = w ? caskof (w, symof (args.only))
                          : here->name == symof (args.only) ? here
                                                            : NULL;

        if (!x)
            die ("there is no cask `%s` here", args.only);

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

    if (args.command != c_run || all.n < 2)
        return all;

    /* One of them can be run, if only one has a program.  */
    casks_t programs = { 0 };
    char *names = "";

    for (uint32_t i = 0; i < all.n; i++)
        if (exists (joined (all.at[i]->folder, "src/main.me")))
        {
            push (&programs, all.at[i]);
            names = print ("%s%s%s", names, *names ? ", " : "",
                           textof (all.at[i]->name));
        }

    if (programs.n > 1)
        die ("-k names the cask to run: %s", names);

    return programs;
}

/* A process compiles one program, so each cask of a workspace gets a new one,
   which reads the same command.  This names its cask.  */
#define member "MELO_MEMBER"

/* Run this command again for each cask in ALL, and return the status.  */
static int
runeach (const casks_t *all)
{
    char **argv = args.line;
    const char *own = ownpath ();
    int bad = 0;

    argv[0] = own ? print ("%s", own) : argv[0];
    goback ();

    for (uint32_t i = 0; i < all->n; i++)
    {
        const char *name = textof (all->at[i]->name);
        struct child child;
        struct outcome end;

        if (options.run != run_main && !options.isquiet)
            printf ("%s%s:\n", i ? "\n" : "", name);

        fflush (NULL);
        setvariable (member, name);

        const char *why = startchild (&child, argv, NULL);

        if (why)
            die ("cannot start %s: %s", argv[0], why);

        waitfor (&child, 1, &end);
        bad |= end.status != 0;
    }

    return bad;
}

/* Do what the command asks for, from the cask HERE, and return the status.  */
static int
workall (const cask_t *here)
{
    trap_t t;

    if (!trapped (&t))
        return 1;

    const char *only = getenv (member);
    casks_t all = { 0 };

    if (only && here->work)
    {
        push (&all, caskof (here->work, symof (only)));
        setvariable (member, NULL);
    }
    else
    {
        only = NULL;
        all = choose (here);
    }

    if (!all.n || !all.at[0])
        die ("there is no cask for this; `melo new NAME` makes one");

    args.path = fromuser (args.path);
    options.root = fromuser (options.root);
    args.machine.script = fromuser (args.machine.script);
    p.isone = all.n == 1 && !only;
    untrap (&t);

    if (all.n == 1)
    {
        p.cask = all.at[0];

        return work ();
    }

    if (args.path)
        die ("-p is for one cask, which -k can name");

    return runeach (&all);
}

/* Print the casks that HERE needs, or that all in its workspace need.  */
static void
showtree (const cask_t *here)
{
    if (here->name)
        printtree (here, 0);

    for (uint32_t i = 0; here->work == here && i < here->members.n; i++)
        printtree (readcask (here->members.at[i]), 0);
}

/* Make the cask or the workspace that `melo new` asks for.  */
static void
makecask (void)
{
    char path[4096];
    const char *folder = unslashed (args.file);

    if (args.iswork)
        return newwork (folder);

    if (!thisfolder (path, sizeof path))
        die ("cannot find this folder");

    bool ishere = !strcmp (folder, ".");
    const char *name = print ("%s", tailof (ishere ? path : folder));

    /* A cask in the folder of a workspace belongs to it.  */
    const cask_t *here = ishere ? NULL : findwork ();
    const cask_t *w = here ? here->work : NULL;

    goback ();
    newcask (folder, name, args.islibrary, w);

    if (w && fullpath (folder, path, sizeof path))
        joinwork (findwork ()->work, path);
}

/* Remove what no program and no line of cask.lock needs.  */
static void
makesmall (void)
{
    if (exists (cachepath))
    {
        cacheopen (cachepath);
        openlock ();
        cacheprune ();
        prunecasks ();
    }

    printf ("removed %" PRIu64 " file%s, %" PRIu64 " KB\n", nremoved,
            nremoved == 1 ? "" : "s", (removed + 1023) / 1024);
}

/* Do what ARGV asks for, and return the code to end with.  */
static int
run (int argc, char **argv)
{
    trap_t t;

    hoststart (argv[0]);

    /* Options have names too.  */
    namestart ();

    if (!trapped (&t))
        return 1;

    readargs (argc, argv);

    if (showlist ())
        return 0;

    if (!options.jobs)
        options.jobs = processors ();

    options.run = args.command == c_test    ? run_test
                  : args.command == c_bench ? run_bench
                                            : run_main;
    p.start = now ();
    startall ();
    nativeadd ((feats_t){ f_default, 0, true });

    if (args.command == c_new)
        return makecask (), 0;

    const cask_t *here
        = args.file && args.command != c_add ? NULL : findwork ();

    if (args.command == c_prune)
        return makesmall (), 0;

    if (args.command == c_clean)
        return !removeall (outside);

    if ((!args.file || args.command == c_add) && !here)
        die ("there is no cask.melo; `melo new .` makes one");

    if (args.command == c_add)
        return adddep (here), 0;

    if (args.command == c_update)
    {
        openlock ();

        if (args.islist)
            showtree (here);
        else
            updateall (here);

        closelock (!args.islist || !here->work);

        return errors != 0;
    }

    untrap (&t);

    return here ? workall (here) : work ();
}

int
main (int argc, char **argv)
{
    endnow (run (argc, argv));
}
