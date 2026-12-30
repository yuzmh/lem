/* link.c - Makes the arguments of the linker.

   Part of the LEM project, under the MIT License.
   SPDX-License-Identifier: MIT

   A program needs the library for C, and the few instructions with which this
   starts a program.  Nothing of a compiler for C belongs to it: only a program
   with numbers that the processor cannot divide, or floats that it does not
   know, gets the functions for these from compiler-rt.

   Each format of object files has its own LLD, with its own arguments.  What
   belongs to a system is looked for in `options.root`, or where the packages of
   Linux have it.  */

#include "build/unit.h"
#include <elf.h>
#include <errno.h>
#include <glob.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

/* The arguments so far.  */
static vec (const char *) args;

#define arg(...) push (&args, print (__VA_ARGS__))

/* Return the last file that PATTERN fits, or NULL.  */
static const char *
findfile (const char *pattern)
{
    glob_t g;
    const char *path = NULL;

    if (!glob (pattern, 0, NULL, &g) && g.gl_pathc)
        path = print ("%s", g.gl_pathv[g.gl_pathc - 1]);

    globfree (&g);

    return path;
}

/* Return what GCC and the packages of Linux call the target.  */
static const char *
usualname (void)
{
    const char *arch = target.object == EM_ARM   ? "arm"
                       : target.object == EM_386 ? "i686"
                                                 : target.arch;

    if (target.iswindows)
        return print ("%s-w64-mingw32", arch);

    size_t n = strlen (target.abi);
    bool issoft = n > 2 && !strcmp (target.abi + n - 2, "sf");

    return print ("%s-%s%s%.*s%s", arch, target.os, n ? "-" : "",
                  (int)(issoft ? n - 2 : n), target.abi,
                  target.object != EM_ARM           ? ""
                  : !strcmp (target.abi, "android") ? "eabi"
                  : issoft                          ? "eabi"
                                                    : "eabihf");
}

/* Return the path of the file NAME of the target's system, or NULL.  */
static const char *
systemfile (const char *name)
{
    static const char *const folders[]
        = { "lib", "usr/lib", "lib64", "usr/lib64" };
    const char *usual = usualname (), *root = options.root;

    if (!root)
        root = target.ishost ? "" : print ("/usr/%s", usual);

    /* A system for two sizes of addresses has a second folder.  */
    if (!options.root && !target.ishost && target.object == EM_386
        && !strcmp (LEM_ARCH, "x86_64") && !strcmp (target.os, "linux"))
    {
        const char *path = findfile (print ("/usr/lib32/%s", name));

        path = path ? path
                    : findfile (print ("/usr/lib/i386-linux-gnu/%s", name));

        if (path)
            return path;
    }

    for (size_t i = 0; i < sizeof folders / sizeof *folders; i++)
    {
        const char *path = print ("%s/%s/%s", root, folders[i], name);

        if (!access (path, R_OK))
            return path;

        /* Android has a folder for each version behind this.  */
        path = findfile (print ("%s/%s/%s/%s%s", root, folders[i], usual,
                                strcmp (target.abi, "android") ? "" : "24/",
                                name));

        if (path)
            return path;
    }

    return NULL;
}

/* Add the file NAME of the system.  If it is not there, end unless ISFREE.  */
static void
addfile (const char *name, bool isfree)
{
    const char *path = systemfile (name);

    if (path)
        push (&args, path);
    else if (!isfree)
        die ("cannot find %s of %s; -r names the folder with its system", name,
             target.name);
}

/* Add the functions for numbers that the processor does not have.  */
static void
addhelper (void)
{
    const char *usual = usualname (), *path = NULL;
    const char *arch = target.object == EM_386 ? "i386" : target.arch;
    const char *const patterns[] = {
        print ("/usr/lib/clang/*/lib/%s*%s*/libclang_rt.builtins.a", arch,
               target.os),
        print ("/usr/lib/clang/*/lib/%s/libclang_rt.builtins-%s.a", target.os,
               arch),
        print ("/usr/lib/llvm-*/lib/clang/*/lib/%s/libclang_rt.builtins-%s.a",
               target.os, arch),
        print ("/usr/lib/gcc/%s/*/libgcc.a", usual),
        target.object == EM_386
            ? "/usr/lib/gcc/x86_64*linux*/*/32/libgcc.a"
            : print ("/usr/lib/gcc/%s*linux*/*/libgcc.a", target.arch),
    };

    path = systemfile ("libclang_rt.builtins.a");

    for (size_t i = 0; !path && i < sizeof patterns / sizeof *patterns; i++)
        path = findfile (patterns[i]);

    if (path)
        push (&args, path);
    else if (target.ishost)
        die ("cannot find libclang_rt.builtins.a, which this program needs for "
             "its numbers");
}

/* Return what loads a program and its libraries.  */
static const char *
loader (void)
{
    static const struct
    {
        const char *name, *path;
    } all[] = {
        { "freebsd", "/libexec/ld-elf.so.1" },
        { "netbsd", "/usr/libexec/ld.elf_so" },
        { "openbsd", "/usr/libexec/ld.so" },
        { "dragonfly", "/usr/libexec/ld-elf.so.2" },
        { "x86_64", "/lib64/ld-linux-x86-64.so.2" },
        { "x86", "/lib/ld-linux.so.2" },
        { "aarch64", "/lib/ld-linux-aarch64.so.1" },
        { "aarch64_be", "/lib/ld-linux-aarch64_be.so.1" },
        { "arm", "/lib/ld-linux-armhf.so.3" },
        { "riscv64", "/lib/ld-linux-riscv64-lp64d.so.1" },
        { "riscv32", "/lib/ld-linux-riscv32-ilp32d.so.1" },
        { "loongarch64", "/lib64/ld-linux-loongarch-lp64d.so.1" },
        { "powerpc64le", "/lib64/ld64.so.2" },
        { "powerpc64", "/lib64/ld64.so.1" },
        { "mips64el", "/lib64/ld.so.1" },
        { "mips64", "/lib64/ld.so.1" },
        { "s390x", "/lib/ld64.so.1" },
        { "sparc64", "/lib64/ld-linux.so.2" },
    };

    if (machine.loader)
        return machine.loader;

    if (!strcmp (target.abi, "android"))
        return target.word == 8 ? "/system/bin/linker64" : "/system/bin/linker";

    /* Linux has one for each processor, and other systems for all.  */
    const char *name = strcmp (target.os, "linux") ? target.os : target.arch;

    for (size_t i = 0; i < sizeof all / sizeof *all; i++)
        if (!strcmp (all[i].name, name))
            return all[i].path;

    return "/lib/ld.so.1";
}

/* The files around a program of ELF: those before it, and those behind.  The
   first one has to be there.  */
struct frame
{
    const char *before[4], *behind[3];
};

/* Return the frame of the target.  */
static const struct frame *
frameof (void)
{
    static const struct frame gnu
        = { { "Scrt1.o" }, { 0 } },
        musl = { { "crt1.o", "crti.o" }, { "crtn.o" } },
        android = { { "crtbegin_dynamic.o" }, { "crtend_android.o" } },
        freebsd
        = { { "Scrt1.o", "crti.o", "crtbeginS.o" }, { "crtendS.o", "crtn.o" } },
        others
        = { { "crt0.o", "crti.o", "crtbegin.o" }, { "crtend.o", "crtn.o" } };

    return !strcmp (target.os, "freebsd")     ? &freebsd
           : strcmp (target.os, "linux")      ? &others
           : !strncmp (target.abi, "musl", 4) ? &musl
           : !strcmp (target.abi, "android")  ? &android
                                              : &gnu;
}

/* Add the libraries that the program names.  */
static void
addlibraries (const nums_t *all)
{
    for (uint32_t i = 0; i < all->n; i++)
    {
        const char *name = textof (all->at[i]);

        /* A path is a library or a script for the linker.  */
        arg ("%s%s", strpbrk (name, "/.") ? "" : "-l", name);
    }
}

/* Add the object files of the program, with TEXTS.  */
static void
addobjects (const char *texts)
{
    for (uint32_t i = 0; i < w.jobs.n; i++)
        push (&args, w.jobs.at[i].path);

    push (&args, texts);
}

/* Add what makes a program smaller, which takes a moment.  */
static void
addsmall (void)
{
    bool issmall = options.level > l_dev;

    arg ("--gc-sections");
    arg (issmall ? "-O2" : "-O0");

    if (issmall && target.format != f_wasm)
        arg ("--icf=all");

    if (issmall && !options.isdebug)
        arg ("-s");

    /* All addresses are known when the program starts, so there is no code that
       finds them later, and nobody can change them.  */
    if (issmall && target.format == f_elf && target.haslibc)
    {
        arg ("-z");
        arg ("now");
    }
}

/* Add the arguments for ELF.  */
static void
elf (const char *texts, const nums_t *libraries, bool ishelped)
{
    bool isexe = options.output == out_exe;
    bool isfree = !target.haslibc;
    bool isstatic = isfree || !strncmp (target.abi, "musl", 4);
    const struct frame *frame = frameof ();

    if (options.output == out_dyn)
        arg ("-shared");
    else if (isstatic)
        arg ("-static");
    else
        arg ("-pie");

    arg ("--as-needed");
    addsmall ();

    if (target.object != EM_MIPS)
        arg ("--hash-style=gnu");

    /* Only tools read the table of sections.  */
    if (options.level == l_min && !options.isdebug && isexe && !isfree)
    {
        arg ("-z");
        arg ("nosectionheader");
    }

    /* No system maps such a program by pages, unless a script says so.  */
    if (!strcmp (target.os, "none") && isexe && !machine.script)
        arg ("-n");

    if (machine.script)
    {
        arg ("-T");
        arg ("%s", machine.script);
    }

    if (machine.entry)
    {
        arg ("-e");
        arg ("%s", machine.entry);
    }

    if (machine.stack)
    {
        arg ("-z");
        arg ("stack-size=%s", machine.stack);
    }

    if (isexe && !isstatic)
    {
        arg ("-dynamic-linker");
        arg ("%s", loader ());
    }

    if (!isfree)
    {
        const char *first = systemfile (frame->before[0]);

        if (!first)
            die ("cannot find %s of %s; -r names the folder with its system",
                 frame->before[0], target.name);

        arg ("-L%.*s", (int)(strrchr (first, '/') - first), first);

        for (int i = 0; isexe && frame->before[i]; i++)
            addfile (frame->before[i], i > 0);
    }

    addobjects (texts);
    addlibraries (libraries);

    if (!isfree)
    {
        arg ("-lm");
        arg ("-lc");
    }

    if (ishelped)
        addhelper ();

    /* A library that is linked for good needs these again.  */
    if (isstatic && !isfree)
        arg ("-lc");

    for (int i = 0; !isfree && isexe && frame->behind[i]; i++)
        addfile (frame->behind[i], true);
}

/* Add the arguments for Windows with the libraries of MinGW.  */
static void
coff (const char *texts, const nums_t *libraries)
{
    static const char *const names[]
        = { "mingw32",  "moldname", "mingwex", "msvcrt",
            "advapi32", "shell32",  "user32",  "kernel32" };
    const char *first = systemfile ("crt2.o");

    if (strcmp (target.abi, "gnu"))
        die ("only the linker of Microsoft knows its libraries; -b obj makes "
             "an object file for it");

    if (!first)
        die ("cannot find crt2.o of MinGW; -r names the folder with it");

    arg ("-m");
    arg (target.object == EM_X86_64    ? "i386pep"
         : target.object == EM_AARCH64 ? "arm64pe"
                                       : "i386pe");
    addsmall ();

    if (options.output == out_dyn)
    {
        arg ("-shared");
        arg ("-e");
        arg (target.object == EM_386 ? "_DllMainCRTStartup@12"
                                     : "DllMainCRTStartup");
        addfile ("dllcrt2.o", false);
    }
    else
        arg ("%s", first);

    arg ("-L%.*s", (int)(strrchr (first, '/') - first), first);
    addobjects (texts);
    addlibraries (libraries);

    /* These need one another.  */
    arg ("--start-group");

    for (size_t i = 0; i < sizeof names / sizeof *names; i++)
        arg ("-l%s", names[i]);

    addhelper ();
    arg ("--end-group");
}

/* Add the arguments for the systems of Apple.  */
static void
macho (const char *texts, const nums_t *libraries)
{
    const char *least = machine.system                 ? machine.system
                        : !strcmp (target.os, "macos") ? "11.0"
                                                       : "14.0";

    if (!options.root)
        die ("-r names the folder of the SDK for %s", target.name);

    arg ("-arch");
    arg (target.object == EM_AARCH64 ? "arm64" : "x86_64");
    arg ("-platform_version");
    arg ("%s", target.os);
    arg ("%s", least);
    arg ("%s", least);
    arg ("-syslibroot");
    arg ("%s", options.root);

    if (options.output == out_dyn)
        arg ("-dylib");

    if (options.level > l_dev)
    {
        arg ("-dead_strip");
        arg ("--icf=safe");
        arg ("-O2");
    }

    if (options.level > l_dev && !options.isdebug)
        arg ("-x");

    addobjects (texts);
    addlibraries (libraries);
    arg ("-lSystem");
}

/* Add the arguments for WebAssembly.  */
static void
wasm (const char *texts, const nums_t *libraries, bool ishelped)
{
    bool isfree = !target.haslibc;

    addsmall ();

    /* What the stack needs too much of ends the program, and is not other
       data.  */
    arg ("--stack-first");
    arg ("-z");
    arg ("stack-size=%s", machine.stack ? machine.stack : "1048576");

    /* The host calls what is exported.  */
    if (isfree || options.output == out_dyn)
        arg ("--no-entry");

    arg ("--export-dynamic");

    if (!isfree)
    {
        const char *first = systemfile ("wasm32-wasi/crt1-command.o");

        first = first ? first : systemfile ("crt1-command.o");

        if (!first)
            die ("cannot find crt1-command.o; -r names the folder of the SDK "
                 "for WASI");

        arg ("-L%.*s", (int)(strrchr (first, '/') - first), first);

        if (options.output == out_exe)
            arg ("%s", first);
    }

    addobjects (texts);
    addlibraries (libraries);

    if (!isfree)
        arg ("-lc");

    if (ishelped)
        addhelper ();
}

/* Add what the linker needs to optimize all units.  */
static void
addlto (void)
{
    int level = options.level == l_min ? 2 : 3;

    arg ("--lto-O%d", level);
    arg ("--lto-CGO%d", level);

    if (target.format == f_macho)
    {
        arg ("-cache_path_lto");
        arg ("%s/../lto", statedir);

        return;
    }

    arg ("--thinlto-jobs=%u", options.jobs);
    arg ("--thinlto-cache-dir=%s/../lto", statedir);

    if (target.format != f_coff)
        arg ("--thinlto-cache-policy=prune_after=336h");

    /* Each function says what it is for, but not the file around them.  */
    if (target.format == f_elf && !target.ishost)
    {
        arg ("--plugin-opt=mcpu=%s", machine.cpu ? machine.cpu : target.cpu);

        if (*target.features)
            arg ("--plugin-opt=-mattr=%s", target.features);
    }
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
                && (t->bits > target.word * 8
                    || (t->kind == t_float && t->bits < 32)))
                return true;
        }
    }

    return false;
}

bool
linkall (const char *path, const nums_t *libraries, const char *texts,
         bool ishelped)
{
    /* Some processors cannot even divide.  An archive costs nothing if the
       program needs none of it.  */
    ishelped |= !target.ishost;

    static const char *const linkers[]
        = { "ld.lld", "ld.lld", "ld64.lld", "wasm-ld" };
    char *new = print ("%s.new", path);
    bool good;

    if (options.output == out_lib)
    {
        addobjects (texts);
        good = w.pack (new, args.at, args.n);
    }
    else
    {
        arg ("%s", linkers[target.format % 4]);

        if (target.format == f_wasm && target.word == 8)
            arg ("-mwasm64");

        if (target.format == f_elf)
            elf (texts, libraries, ishelped);
        else if (target.format == f_coff)
            coff (texts, libraries);
        else if (target.format == f_macho)
            macho (texts, libraries);
        else if (target.format != f_wasm)
            die ("LEM cannot link programs for %s yet; -b obj makes an object "
                 "file",
                 target.name);
        else
            wasm (texts, libraries, ishelped);

        if (options.lto)
            addlto ();

        arg ("--threads=%u", options.jobs > 8 ? 8 : options.jobs);
        arg ("-o");
        arg ("%s", new);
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
