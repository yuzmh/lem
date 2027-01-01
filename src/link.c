/* link.c - Makes the arguments of the linker.

   Part of the Melo project, under the MIT License.
   SPDX-License-Identifier: MIT

   A program needs the library for C, and the few instructions with which this
   starts a program.  Nothing of a compiler for C belongs to it: only a program
   with numbers that the processor cannot divide, or floats that it does not
   know, gets the functions for these from compiler-rt.

   Each format of object files has its own LLD, with its own arguments.  What
   belongs to a system is looked for in `options.root`, or where the packages of
   Linux have it.  */

#include "unit.h"
#include <errno.h>
#include <stdio.h>
#include <string.h>

/* The arguments so far.  */
static vec (const char *) args;

#define arg(...) push (&args, print (__VA_ARGS__))

/* Add a flag and its value.  */
static void
pair (const char *flag, const char *value)
{
    push (&args, flag);
    push (&args, value);
}

/* Keep the path FOUND in DATA.  */
static void
keeplast (void *data, const char *found)
{
    *(const char **)data = print ("%s", found);
}

/* Return the last file that PATTERN fits, or NULL.  */
static const char *
findfile (const char *pattern)
{
    const char *path = NULL;

    matchfiles (pattern, keeplast, &path);

    return path;
}

/* Return what GCC and the packages of Linux call the target.  */
static const char *
usualname (void)
{
    const char *arch = target.object == em_arm   ? "arm"
                       : target.object == em_386 ? "i686"
                                                 : target.arch;

    if (target.iswindows)
        return print ("%s-w64-mingw32", arch);

    return print ("%s-%s%s%s", arch, target.os, *target.env ? "-" : "",
                  target.env);
}

/* Return the path of the file NAME of the target's system, or NULL.  */
static const char *
systemfile (const char *name)
{
    static const char *const folders[]
        = { "lib", "usr/lib", "lib64", "usr/lib64" };
    const char *usual = usualname (), *root = options.root;

    if (!root)
        root = target.ishost ? systemroot () : print ("/usr/%s", usual);

    /* A system for two sizes of addresses has a second folder.  */
    if (!options.root && !target.ishost && target.object == em_386
        && !strcmp (MELO_ARCH, "x86_64") && target.islinux)
    {
        const char *path = findfile (print ("/usr/lib32/%s", name));

        path = path ? path
                    : findfile (print ("/usr/lib/i386-linux-gnu/%s", name));

        if (path)
            return path;
    }

    for (size_t i = 0; i < countin (folders); i++)
    {
        const char *path = print ("%s/%s/%s", root, folders[i], name);

        if (exists (path))
            return path;

        /* Android has a folder for each version behind this.  */
        path = findfile (print ("%s/%s/%s/%s%s", root, folders[i], usual,
                                target.isandroid ? "24/" : "", name));

        if (path)
            return path;
    }

    return NULL;
}

/* Return the path of the file NAME of the system, or NULL.  If it is not
   there, end unless ISFREE.  */
static const char *
needfile (const char *name, bool isfree)
{
    const char *path = systemfile (name);

    if (!path && !isfree)
        die ("cannot find %s of %s; -r names the folder with its system", name,
             target.name);

    return path;
}

/* Add the file NAME of the system.  If it is not there, end unless ISFREE.  */
static void
addfile (const char *name, bool isfree)
{
    const char *path = needfile (name, isfree);

    if (path)
        push (&args, path);
}

/* Look for libraries in the folder of the file at PATH.  */
static void
addfolder (const char *path)
{
    arg ("-L%.*s", (int)(strrchr (path, '/') - path), path);
}

/* Add the functions for numbers that the processor does not have.  */
static void
addhelper (void)
{
    const char *usual = usualname (), *path = NULL;
    const char *arch = target.object == em_386 ? "i386" : target.arch;
    /* The libraries of the compilers for C that are here.  Those of MinGW are
       in the folder of its toolchain.  */
    const char *here
        = target.ishost && target.iswindows ? systemroot () : "/usr";
    const char *const patterns[] = {
        print ("%s/lib/clang/*/lib/%s*%s*/libclang_rt.builtins.a", here, arch,
               target.os),
        print ("%s/lib/clang/*/lib/%s/libclang_rt.builtins-%s.a", here,
               target.os, arch),
        print ("%s/lib/llvm-*/lib/clang/*/lib/%s/libclang_rt.builtins-%s.a",
               here, target.os, arch),
        print ("%s/lib/gcc/%s/*/libgcc.a", here, usual),
        target.object == em_386
            ? print ("%s/lib/gcc/x86_64*linux*/*/32/libgcc.a", here)
            : print ("%s/lib/gcc/%s*linux*/*/libgcc.a", here, target.arch),
    };

    /* The BSDs have it with their other libraries.  */
    static const char *const names[]
        = { "libclang_rt.builtins.a", "libcompiler_rt.a", "libgcc.a" };

    for (size_t i = 0; !path && i < countin (names); i++)
        path = systemfile (names[i]);

    for (size_t i = 0; !path && i < countin (patterns); i++)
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

    if (target.isandroid)
        return target.word == 8 ? "/system/bin/linker64" : "/system/bin/linker";

    /* Linux has one for each processor, and other systems for all.  */
    const char *name = target.islinux ? target.arch : target.os;

    for (size_t i = 0; i < countin (all); i++)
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

    return target.isfreebsd   ? &freebsd
           : !target.islinux  ? &others
           : target.ismusl    ? &musl
           : target.isandroid ? &android
                              : &gnu;
}

/* Add the words of LIST, each behind FLAG if there is one.  */
static void
addwords (const char *flag, const char *list)
{
    for (; *(list += strspn (list, " ")); list += strcspn (list, " "))
    {
        if (flag)
            push (&args, flag);

        arg ("%.*s", (int)strcspn (list, " "), list);
    }
}

/* Return VALUE, or what is USUAL if nobody has set it.  */
static const char *
orusual (const char *value, const char *usual)
{
    return value ? value : usual;
}

/* Add the object files of the program, with TEXTS, and the libraries ALL that
   it names.  */
static void
addparts (const char *texts, const nums_t *all)
{
    for (uint32_t i = 0; i < w.jobs.n; i++)
        push (&args, w.jobs.at[i].path);

    push (&args, texts);

    for (uint32_t i = 0; i < all->n; i++)
    {
        const char *name = textof (all->at[i]);

        /* A path is a library or a script for the linker.  */
        arg ("%s%s", strpbrk (name, "/.") ? "" : "-l", name);
    }
}

/* Add what makes a program smaller, which takes a moment.  */
static void
addsmall (void)
{
    bool issmall = options.level > l_dev;
    const char *strip
        = orusual (machine.strip, issmall && !options.isdebug ? "all" : "none");

    if (!says (machine.gc, "no"))
        arg ("--gc-sections");

    arg (issmall ? "-O2" : "-O0");

    if (target.format != f_wasm)
        arg ("--icf=%s", orusual (machine.icf, issmall ? "all" : "none"));

    if (*strip != 'n')
        arg (*strip == 'a' ? "-s" : "-S");

    /* All addresses are known when the program starts, so there is no code that
       finds them later, and nobody can change them.  */
    if (target.format == f_elf && target.haslibc && (issmall || machine.bind))
        pair ("-z", orusual (machine.bind, "now"));
}

/* Add the arguments for ELF.  */
static void
elf (const char *texts, const nums_t *libraries, bool ishelped)
{
    bool isexe = options.output == out_exe;
    bool haslibc = target.haslibc;
    bool isstatic = !haslibc || target.ismusl;
    const struct frame *frame = frameof ();

    if (options.output == out_dyn)
        arg ("-shared");
    else if (isstatic)
        arg ("-static");
    else
        arg (says (machine.reloc, "static") ? "-no-pie" : "-pie");

    /* A library can be a script, whose paths begin at the root.  */
    if (options.root)
        arg ("--sysroot=%s", options.root);

    arg ("--as-needed");
    addsmall ();

    if (target.object != em_mips)
        arg ("--hash-style=gnu");

    /* Only tools read the table of sections.  */
    if (options.level == l_min && !options.isdebug && isexe && haslibc)
        pair ("-z", "nosectionheader");

    /* No system maps such a program by pages, unless a script says so.  */
    if (target.isbare && isexe && !machine.script)
        arg ("-n");

    if (machine.script)
        pair ("-T", machine.script);

    if (machine.entry)
        pair ("-e", machine.entry);

    if (machine.stack)
        pair ("-z", print ("stack-size=%s", machine.stack));

    if (machine.id)
        arg ("--build-id=%s", machine.id);

    if (machine.soname)
        pair ("-soname", machine.soname);

    if (machine.rpath)
        pair ("-rpath", machine.rpath);

    if (isexe && !isstatic)
        pair ("-dynamic-linker", loader ());

    if (haslibc)
    {
        addfolder (needfile (frame->before[0], false));

        for (int i = 0; isexe && frame->before[i]; i++)
            addfile (frame->before[i], i > 0);
    }

    addparts (texts, libraries);

    if (haslibc)
    {
        if (target.hasthreads)
            arg ("-lpthread");

        arg ("-lm");
        arg ("-lc");
    }

    if (ishelped)
        addhelper ();

    /* A library that is linked for good needs these again.  */
    if (isstatic && haslibc)
        arg ("-lc");

    for (int i = 0; haslibc && isexe && frame->behind[i]; i++)
        addfile (frame->behind[i], true);
}

/* Add the arguments for Windows with the libraries of MinGW.  */
static void
coff (const char *texts, const nums_t *libraries)
{
    static const char *const names[]
        = { "mingw32",  "moldname", "mingwex", "msvcrt",
            "advapi32", "shell32",  "user32",  "kernel32" };

    if (strcmp (target.abi, "gnu"))
        die ("only the linker of Microsoft knows its libraries; -b obj makes "
             "an object file for it");

    const char *first = needfile ("crt2.o", false);

    pair ("-m", target.object == em_x86_64    ? "i386pep"
                : target.object == em_aarch64 ? "arm64pe"
                                              : "i386pe");
    addsmall ();

    /* The same text gives the same bytes, at any time.  */
    arg ("--no-insert-timestamp");

    if (options.output == out_dyn)
    {
        arg ("-shared");
        pair ("-e", target.object == em_386 ? "_DllMainCRTStartup@12"
                                            : "DllMainCRTStartup");
        addfile ("dllcrt2.o", false);
    }
    else
        push (&args, first);

    addfolder (first);
    addparts (texts, libraries);

    /* These need one another.  */
    arg ("--start-group");

    for (size_t i = 0; i < countin (names); i++)
        arg ("-l%s", names[i]);

    addhelper ();
    arg ("--end-group");
}

/* Add the arguments for the systems of Apple.  */
static void
macho (const char *texts, const nums_t *libraries)
{
    const char *root = options.root    ? options.root
                       : target.ishost ? systemroot ()
                                       : NULL;

    if (!root)
        die ("-r names the folder of the SDK for %s", target.name);

    pair ("-arch", target.object == em_aarch64 ? "arm64" : "x86_64");
    pair ("-platform_version", target.os);
    /* The oldest version, and that of the SDK.  */
    pair (target.system, target.system);
    pair ("-syslibroot", root);

    if (options.output == out_dyn)
        arg ("-dylib");

    if (options.level > l_dev)
    {
        if (!says (machine.gc, "no"))
            arg ("-dead_strip");

        arg ("--icf=%s", orusual (machine.icf, "safe"));
        arg ("-O2");

        if (!options.isdebug && !says (machine.strip, "none"))
            arg (says (machine.strip, "debug") ? "-S" : "-x");
    }

    addparts (texts, libraries);
    arg ("-lSystem");
}

/* Add the arguments for WebAssembly.  */
static void
wasm (const char *texts, const nums_t *libraries, bool ishelped)
{
    addsmall ();

    /* What the stack needs too much of ends the program, and is not other
       data.  */
    arg ("--stack-first");
    pair ("-z",
          print ("stack-size=%s", machine.stack ? machine.stack : "1048576"));

    /* The host calls what is exported.  */
    if (!target.haslibc || options.output == out_dyn)
        arg ("--no-entry");

    arg ("--export-dynamic");

    if (target.haslibc)
    {
        const char *first = systemfile ("wasm32-wasi/crt1-command.o");

        first = first ? first : needfile ("crt1-command.o", false);
        addfolder (first);

        if (options.output == out_exe)
            push (&args, first);
    }

    addparts (texts, libraries);

    if (target.haslibc)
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

    /* The same as `newmachine` says.  */
    if (!says (machine.fuse, "yes"))
        pair ("-mllvm", "-fp-contract=off");

    if (target.format == f_macho)
    {
        pair ("-cache_path_lto", print ("%s/../lto", statedir));

        return;
    }

    arg ("--thinlto-jobs=%u", options.jobs);
    arg ("--thinlto-cache-dir=%s/../lto", statedir);

    if (target.format != f_coff)
        arg ("--thinlto-cache-policy=prune_after=336h:cache_size_bytes=1g");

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

/* End if a setting is only for the linker of another format.  */
static void
looksettings (void)
{
    static const char *const names[]
        = { "script", "entry", "loader", "bind", "id", "soname", "rpath" };

    for (size_t i = 0; target.format != f_elf && i < countin (names); i++)
        if (*valueat (&machine, settingfor (names[i])))
            die ("the linker for %s has no setting `%s`", target.name,
                 names[i]);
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
        addparts (texts, &(nums_t){ 0 });
        good = w.pack (new, args.at, args.n);
    }
    else
    {
        looksettings ();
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
            die ("Melo cannot link programs for %s yet; -b obj makes an object "
                 "file",
                 target.name);
        else
            wasm (texts, libraries, ishelped);

        if (options.lto)
            addlto ();

        addwords ("-mllvm", llvmoptions ());

        if (machine.args)
            addwords (NULL, machine.args);

        arg ("--threads=%u", options.jobs > 8 ? 8 : options.jobs);
        pair ("-o", new);
        good = w.link (args.at, args.n);
    }

    vecdrop (&args);

    /* A program that runs keeps its old file.  */
    if (good && !movefile (new, path))
        die ("cannot write %s: %s", path, strerror (errno));

    if (!good)
    {
        remove (new);

        /* LLVM does not see when a file that it kept is damaged.  */
        if (options.lto)
            removeall (print ("%s/../lto", statedir));
    }

    return good;
}
