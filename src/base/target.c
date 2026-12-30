/* target.c - The processors and systems that programs can be for.

   Part of the LEM project, under the MIT License.
   SPDX-License-Identifier: MIT

   A name goes from what matters most to what matters least: the processor, the
   system, and how functions call one another there.  The last one only is
   there where a system has several.  LLVM has a name with a vendor between
   them, which says nothing, so `settarget` puts that together.

   All that depends on a target is in the tables of this file, or asks for the
   members of `target`.  */

#include "lem.h"
#include <elf.h>
#include <stdio.h>
#include <string.h>

target_t target;

#define set(os) (1u << (os))
#define bsds (set (os_freebsd) | set (os_netbsd) | set (os_openbsd))
#define usual (set (os_linux) | set (os_none))

static const struct arch
{
    const char *name, *llvm, *cpu, *features;
    const char *calls;
    uint16_t systems; /* Those that run on it.  */
    uint16_t object;
    uint8_t word, atomic;
    bool isbig;
} archs[] = {
    { "x86_64", "x86_64", "x86-64", "", "",
      usual | bsds | set (os_windows) | set (os_macos), EM_X86_64, 8, 8, 0 },
    { "x86", "i686", "i686", "+sse2", "", usual | bsds | set (os_windows),
      EM_386, 4, 8, 0 },
    { "aarch64", "aarch64", "generic", "+neon", "",
      usual | bsds | set (os_windows) | set (os_macos) | set (os_ios),
      EM_AARCH64, 8, 8, 0 },
    { "aarch64_be", "aarch64_be", "generic", "+neon", "", usual, EM_AARCH64, 8,
      8, 1 },
    { "arm", "armv7", "generic", "+vfp3,+neon", "aapcs", usual | bsds, EM_ARM,
      4, 8, 0 },
    { "thumbv6m", "thumbv6m", "cortex-m0", "", "aapcs", set (os_none), EM_ARM,
      4, 4, 0 },
    { "thumbv7m", "thumbv7m", "cortex-m3", "", "aapcs", set (os_none), EM_ARM,
      4, 4, 0 },
    { "thumbv7em", "thumbv7em", "cortex-m4", "", "aapcs", set (os_none), EM_ARM,
      4, 4, 0 },
    { "thumbv8m", "thumbv8m.main", "cortex-m33", "", "aapcs", set (os_none),
      EM_ARM, 4, 4, 0 },
    { "riscv64", "riscv64", "generic-rv64", "+m,+a,+f,+d,+c", "lp64d",
      usual | set (os_freebsd) | set (os_openbsd), EM_RISCV, 8, 8, 0 },
    { "riscv32", "riscv32", "generic-rv32", "+m,+a,+f,+d,+c", "ilp32d", usual,
      EM_RISCV, 4, 4, 0 },
    { "loongarch64", "loongarch64", "generic-la64", "+f,+d", "lp64d", usual,
      EM_LOONGARCH, 8, 8, 0 },
    { "powerpc64le", "powerpc64le", "ppc64le", "+altivec,+vsx", "elfv2",
      usual | set (os_freebsd), EM_PPC64, 8, 8, 0 },
    { "powerpc64", "powerpc64", "ppc64", "", "elfv2",
      usual | set (os_freebsd) | set (os_openbsd), EM_PPC64, 8, 8, 1 },
    { "powerpc", "powerpc", "ppc", "", "", usual | set (os_netbsd), EM_PPC, 4,
      4, 1 },
    { "mips64el", "mips64el", "mips64r2", "", "n64", usual | set (os_openbsd),
      EM_MIPS, 8, 8, 0 },
    { "mips64", "mips64", "mips64r2", "", "n64", usual | set (os_openbsd),
      EM_MIPS, 8, 8, 1 },
    { "mipsel", "mipsel", "mips32r2", "+fpxx,+nooddspreg", "o32", usual,
      EM_MIPS, 4, 4, 0 },
    { "mips", "mips", "mips32r2", "+fpxx,+nooddspreg", "o32",
      usual | set (os_netbsd), EM_MIPS, 4, 4, 1 },
    { "s390x", "s390x", "z10", "", "", usual, EM_S390, 8, 8, 1 },
    { "sparc64", "sparc64", "v9", "", "", usual | bsds, EM_SPARCV9, 8, 8, 1 },
    { "wasm32", "wasm32", "generic", "", "", set (os_none) | set (os_wasi), 0,
      4, 8, 0 },
    { "wasm64", "wasm64", "generic", "", "", set (os_none), 0, 8, 8, 0 },
};

/* The systems, in the order of `enum system`.  The first ABI is the usual one,
   and "" the only one.  */
static const struct
{
    const char *name, *llvm; /* LLVM puts the vendor before the system.  */
    const char *abis[4];
} systems[] = {
    [os_linux] = { "linux", "unknown-linux", { "gnu", "musl", "android" } },
    [os_windows] = { "windows", "pc-windows", { "gnu", "msvc" } },
    [os_macos] = { "macos", "apple-macosx11.0.0", { "" } },
    [os_ios] = { "ios", "apple-ios14.0.0", { "" } },
    [os_freebsd] = { "freebsd", "unknown-freebsd14", { "" } },
    [os_netbsd] = { "netbsd", "unknown-netbsd10", { "" } },
    [os_openbsd] = { "openbsd", "unknown-openbsd", { "" } },
    [os_wasi] = { "wasi", "unknown-wasip1", { "" } },
    [os_none] = { "none", "unknown-none", { "" } },
};

#define countin(x) (sizeof (x) / sizeof *(x))

/* Return whether the system OS has ABI on the processor X.  */
static bool
hasabi (const struct arch *x, int os, const char *abi)
{
    /* Google only has these.  */
    if (!strcmp (abi, "android"))
        return !strcmp (x->name, "x86_64") || !strcmp (x->name, "x86")
               || !strcmp (x->name, "aarch64") || !strcmp (x->name, "arm")
               || !strcmp (x->name, "riscv64");

    (void)os;

    return true;
}

/* Return what LLVM calls the ABI of the processor X there.  */
static const char *
environment (const struct arch *x, int os, const char *abi)
{
    bool isarm = x->object == EM_ARM;

    if (os == os_none)
        return isarm            ? !strcmp (x->name, "arm") ? "-eabihf" : "-eabi"
               : x->object == 0 ? ""
                                : "-elf";

    if (os == os_netbsd && isarm)
        return "-eabihf";

    if (!*abi)
        return isarm ? "-gnueabihf" : "";

    if (!strcmp (abi, "android"))
        return isarm ? "-androideabi24" : "-android24";

    if (isarm)
        return print ("-%seabihf", abi);

    if (x->object == EM_MIPS && x->word == 8)
        return print ("-%sabi64", abi);

    return print ("-%s", abi);
}

/* End, as nothing is built for NAME.  */
static void __attribute__ ((noreturn))
unknown (const char *name)
{
    die ("there is no target `%s`; `lem targets` lists them, such as "
         "aarch64-linux-gnu",
         name);
}

void
settarget (const char *name)
{
    char text[64], *part[3] = { text, "", "" };
    const struct arch *x = NULL;
    int os = -1, abi = -1;

    if (strlen (name) >= sizeof text)
        unknown (name);

    strcpy (text, name);

    for (int i = 1; i < 3; i++)
    {
        char *at = strchr (part[i - 1], '-');

        if (!at)
            break;

        *at = 0;
        part[i] = at + 1;
    }

    for (size_t i = 0; i < countin (archs); i++)
        if (!strcmp (archs[i].name, part[0]))
            x = archs + i;

    for (size_t i = 0; i < countin (systems); i++)
        if (!strcmp (systems[i].name, part[1]))
            os = (int)i;

    if (!x || os < 0 || !(x->systems & set (os)))
        unknown (name);

    for (int i = 0; i < 4 && systems[os].abis[i]; i++)
        if (abi < 0 && (!*part[2] || !strcmp (systems[os].abis[i], part[2]))
            && hasabi (x, os, systems[os].abis[i]))
            abi = i;

    if (abi < 0)
        unknown (name);

    const char *calls = systems[os].abis[abi];
    bool isapple = os == os_macos || os == os_ios;

    target = (target_t){
        .name = print ("%s-%s%s%s", x->name, systems[os].name,
                       *calls ? "-" : "", calls),
        .triple = print ("%s-%s%s",
                         isapple && x->object == EM_AARCH64 ? "arm64" : x->llvm,
                         systems[os].llvm, environment (x, os, calls)),
        .arch = x->name,
        .os = systems[os].name,
        .abi = calls,
        .cpu = isapple && x->object == EM_AARCH64 ? "apple-a14" : x->cpu,
        .features = x->features,
        .calls = x->calls,
        .system = (uint8_t)os,
        .format = os == os_windows ? f_coff
                  : isapple        ? f_macho
                  : !x->object     ? f_wasm
                                   : f_elf,
        .word = x->word,
        .atomic = x->atomic,
        .object = x->object,
        .isbig = x->isbig,
        .isx86 = x->object == EM_X86_64 || x->object == EM_386,

        /* The first PowerPCs had none, and neither has a small ARM.  */
        .hasroot = strncmp (x->name, "thumb", 5) && x->object != EM_PPC
                   && strcmp (x->name, "powerpc64"),

        .haslibc = os != os_none,
        .isunix = os != os_windows && os != os_none && os != os_wasi,
    };

    /* The library for C of glibc on this one is older than the new ABI.  */
    if (!strcmp (x->name, "powerpc64") && os == os_linux
        && !strcmp (calls, "gnu"))
        target.calls = "elfv1";

    target.ishost = !strcmp (target.name, LEM_HOST);
}

void
printtargets (void)
{
    for (size_t i = 0; i < countin (archs); i++)
        for (size_t os = 0; os < countin (systems); os++)
            for (int k = 0; k < 4 && systems[os].abis[k]; k++)
            {
                const char *abi = systems[os].abis[k];

                if (!(archs[i].systems & set (os))
                    || !hasabi (archs + i, (int)os, abi))
                    continue;

                const char *name
                    = print ("%s-%s%s%s", archs[i].name, systems[os].name,
                             *abi ? "-" : "", abi);

                printf ("%s%s\n", name,
                        strcmp (name, LEM_HOST) ? "" : "  (this computer)");
            }
}
