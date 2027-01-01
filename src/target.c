/* target.c - The processors and systems that programs can be for.

   Part of the Melo project, under the MIT License.
   SPDX-License-Identifier: MIT

   A name is the system, the processor, and how functions call one another
   where a system has several ways: `linux/x86_64-gnu`, `none/thumb`.  It says
   nothing of what one processor can do more than others, which `machine` has.
   LLVM has another order, and a vendor between them that says nothing.

   All that depends on a target is in the tables of this file, or asks for the
   members of `target`.  */

#include "melo.h"
#include <stddef.h>
#include <stdio.h>
#include <string.h>

target_t target;
struct machine machine;

/* What a processor has.  */
enum
{
    a_big = 1,   /* The first byte of a number is its largest.  */
    a_root = 2,  /* An instruction for square roots.  */
    a_arm = 4,   /* The ABI says where floats are.  */
    a_apple = 8, /* This line is for the systems of Apple.  */
    a_coff = 16, /* And this one for those with the files of Windows.  */
    a_simd = 32  /* Registers of 16 bytes for several numbers.  */
};

/* The names of Melo and of LLVM, the part of LLVM that knows it, the usual
   processor with its features, its ABI for LLVM, its number in ELF, the bytes
   of an address, those of an atomic, and what else it has.  The first line of a
   name that suits the system counts.  */
static const struct arch
{
    const char *name, *llvm, *part, *cpu, *features, *calls;
    uint16_t object;
    uint8_t word, atomic, has;
} archs[] = {
    { "x86_64", "x86_64", "X86", "x86-64", "", "", em_x86_64, 8, 8,
      a_root | a_simd },
    { "x86", "i686", "X86", "i686", "+sse2", "", em_386, 4, 8,
      a_root | a_simd },

    { "aarch64", "arm64", "AArch64", "apple-a14", "+neon", "", em_aarch64, 8, 8,
      a_root | a_apple | a_simd },
    { "aarch64", "aarch64", "AArch64", "generic", "+neon", "", em_aarch64, 8, 8,
      a_root | a_simd },
    { "aarch64_be", "aarch64_be", "AArch64", "generic", "+neon", "", em_aarch64,
      8, 8, a_big | a_root | a_simd },
    { "aarch64_32", "arm64_32", "AArch64", "generic", "+neon", "", em_aarch64,
      4, 8, a_root | a_apple | a_simd },
    { "arm", "armv7", "ARM", "generic", "+vfp3,+neon", "aapcs", em_arm, 4, 8,
      a_root | a_arm | a_simd },
    { "armeb", "armebv7", "ARM", "generic", "+vfp3,+neon", "aapcs", em_arm, 4,
      8, a_big | a_root | a_arm | a_simd },
    { "thumb", "thumbv7", "ARM", "cortex-a9", "+vfp3,+neon", "aapcs", em_arm, 4,
      8, a_root | a_arm | a_coff | a_simd },
    { "thumb", "thumb", "ARM", "cortex-m3", "", "aapcs", em_arm, 4, 4, a_arm },
    { "thumbeb", "thumbeb", "ARM", "cortex-m3", "", "aapcs", em_arm, 4, 4,
      a_big | a_arm },

    { "riscv64", "riscv64", "RISCV", "generic-rv64", "+m,+a,+f,+d,+c", "lp64d",
      em_riscv, 8, 8, a_root },
    { "riscv32", "riscv32", "RISCV", "generic-rv32", "+m,+a,+f,+d,+c", "ilp32d",
      em_riscv, 4, 4, a_root },
    { "riscv64be", "riscv64be", "RISCV", "generic-rv64", "+m,+a,+f,+d,+c",
      "lp64d", em_riscv, 8, 8, a_big | a_root },
    { "riscv32be", "riscv32be", "RISCV", "generic-rv32", "+m,+a,+f,+d,+c",
      "ilp32d", em_riscv, 4, 4, a_big | a_root },

    { "loongarch64", "loongarch64", "LoongArch", "generic-la64", "+f,+d",
      "lp64d", em_loongarch, 8, 8, a_root },
    { "loongarch32", "loongarch32", "LoongArch", "generic-la32", "+f,+d",
      "ilp32d", em_loongarch, 4, 4, a_root },

    { "powerpc64le", "powerpc64le", "PowerPC", "ppc64le", "", "elfv2", em_ppc64,
      8, 8, a_root | a_simd },
    { "powerpc64", "powerpc64", "PowerPC", "ppc64", "", "elfv2", em_ppc64, 8, 8,
      a_big },
    { "powerpcle", "powerpcle", "PowerPC", "ppc", "", "", em_ppc, 4, 4, 0 },
    { "powerpc", "powerpc", "PowerPC", "ppc", "", "", em_ppc, 4, 4, a_big },

    { "mips64el", "mips64el", "Mips", "mips64r2", "", "n64", em_mips, 8, 8,
      a_root },
    { "mips64", "mips64", "Mips", "mips64r2", "", "n64", em_mips, 8, 8,
      a_big | a_root },
    { "mipsel", "mipsel", "Mips", "mips32r2", "+fpxx,+nooddspreg", "o32",
      em_mips, 4, 4, a_root },
    { "mips", "mips", "Mips", "mips32r2", "+fpxx,+nooddspreg", "o32", em_mips,
      4, 4, a_big | a_root },

    { "s390x", "s390x", "SystemZ", "z10", "", "", em_s390, 8, 8,
      a_big | a_root },
    { "sparc64", "sparc64", "Sparc", "v9", "", "", em_sparcv9, 8, 8,
      a_big | a_root },
    { "sparc", "sparc", "Sparc", "v8", "", "", em_sparc, 4, 4, a_big | a_root },
    { "sparcel", "sparcel", "Sparc", "v8", "", "", em_sparc, 4, 4, a_root },
    { "m68k", "m68k", "M68k", "M68020", "", "", em_68k, 4, 4, a_big },
    { "hexagon", "hexagon", "Hexagon", "hexagonv68", "", "", em_qdsp6, 4, 8,
      0 },
    { "csky", "csky", "CSKY", "ck860", "", "", em_csky, 4, 4, 0 },
    { "arc", "arc", "ARC", "generic", "", "", em_arc_compact, 4, 4, 0 },
    { "xtensa", "xtensa", "Xtensa", "generic", "", "", em_xtensa, 4, 4, 0 },
    { "ve", "ve", "VE", "generic", "", "", em_ve, 8, 8, 0 },

    { "avr", "avr", "AVR", "atmega328p", "", "", em_avr, 2, 1, 0 },
    { "msp430", "msp430", "MSP430", "msp430x", "", "", em_msp430, 2, 2, 0 },
    { "bpf", "bpfel", "BPF", "v3", "", "", em_bpf, 8, 8, 0 },
    { "bpfeb", "bpfeb", "BPF", "v3", "", "", em_bpf, 8, 8, a_big },
    { "lanai", "lanai", "Lanai", "generic", "", "", em_lanai, 4, 4, a_big },
    { "xcore", "xcore", "XCore", "generic", "", "", em_xcore, 4, 4, 0 },

    { "wasm32", "wasm32", "WebAssembly", "generic", "", "", 0, 4, 8, a_root },
    { "wasm64", "wasm64", "WebAssembly", "generic", "", "", 0, 8, 8, a_root },
};

/* What a system has.  */
enum
{
    s_libc = 1,
    s_unix = 2,
    s_windows = 4,
    s_apple = 8,
    s_linux = 16,
    s_freebsd = 32,
    s_wasi = 64,
    s_bare = 128,
    s_threads = 256
};

/* The systems: their names, the processors that they run on, and their ABIs,
   the usual one first.  UEFI has the files and calls of Windows, and LLVM only
   knows it by itself for one processor.  */
static const struct os
{
    const char *name, *llvm, *archs, *abis;
    uint16_t has;
    uint8_t format;
} systems[] = {
    { "linux", "unknown-linux",
      "x86_64 x86 aarch64 aarch64_be arm armeb thumb thumbeb riscv64 riscv32 "
      "riscv64be riscv32be loongarch64 loongarch32 powerpc64le powerpc64 "
      "powerpcle powerpc mips64el mips64 mipsel mips s390x sparc64 sparc m68k "
      "hexagon csky arc xtensa ve",
      "gnu musl android ohos gnusf muslsf gnux32 muslx32 gnun32 musln32 "
      "gnuilp32",
      s_libc | s_unix | s_linux, f_elf },
    { "windows", "pc-windows", "x86_64 x86 aarch64 thumb", "gnu msvc cygwin",
      s_libc | s_windows, f_coff },
    { "uefi", "unknown-windows", "x86_64 x86 aarch64 thumb", "", 0, f_coff },

    { "macos", "apple-macosx", "x86_64 aarch64", "", s_libc | s_unix | s_apple,
      f_macho },
    { "ios", "apple-ios", "aarch64 x86_64", " sim macabi",
      s_libc | s_unix | s_apple, f_macho },
    { "tvos", "apple-tvos", "aarch64 x86_64", " sim", s_libc | s_unix | s_apple,
      f_macho },
    { "watchos", "apple-watchos", "aarch64 aarch64_32 x86_64", " sim",
      s_libc | s_unix | s_apple, f_macho },
    { "visionos", "apple-xros", "aarch64", " sim", s_libc | s_unix | s_apple,
      f_macho },
    { "driverkit", "apple-driverkit", "aarch64 x86_64", "",
      s_libc | s_unix | s_apple, f_macho },

    { "freebsd", "unknown-freebsd",
      "x86_64 x86 aarch64 arm riscv64 powerpc64le powerpc64 powerpc sparc64",
      "", s_libc | s_unix | s_freebsd | s_threads, f_elf },
    { "netbsd", "unknown-netbsd",
      "x86_64 x86 aarch64 aarch64_be arm armeb riscv64 riscv32 powerpc "
      "mips64el "
      "mips64 mipsel mips sparc64 sparc m68k",
      "", s_libc | s_unix | s_threads, f_elf },
    { "openbsd", "unknown-openbsd",
      "x86_64 x86 aarch64 arm riscv64 powerpc64 powerpc mips64el mips64 "
      "sparc64",
      "", s_libc | s_unix | s_threads, f_elf },
    { "dragonfly", "unknown-dragonfly", "x86_64", "",
      s_libc | s_unix | s_threads, f_elf },
    { "solaris", "pc-solaris", "x86_64 x86 sparc64 sparc", "", s_libc | s_unix,
      f_elf },
    { "aix", "ibm-aix", "powerpc64 powerpc", "", s_libc | s_unix, f_xcoff },
    { "zos", "ibm-zos", "s390x", "", s_libc | s_unix, f_goff },

    { "hurd", "unknown-hurd", "x86_64 x86 aarch64", "gnu", s_libc | s_unix,
      f_elf },
    { "haiku", "unknown-haiku",
      "x86_64 x86 aarch64 arm riscv64 powerpc sparc64 m68k", "",
      s_libc | s_unix, f_elf },
    { "fuchsia", "unknown-fuchsia", "x86_64 aarch64 riscv64", "",
      s_libc | s_unix, f_elf },
    { "serenity", "pc-serenity", "x86_64 aarch64 riscv64", "", s_libc | s_unix,
      f_elf },
    { "managarm", "pc-managarm", "x86_64 aarch64 riscv64", "mlibc",
      s_libc | s_unix, f_elf },
    { "hermit", "unknown-hermit", "x86_64 aarch64 riscv64", "", s_libc, f_elf },
    { "rtems", "unknown-rtems",
      "x86 aarch64 arm thumb riscv64 riscv32 powerpc sparc64 sparc mips m68k",
      "", s_libc | s_unix, f_elf },
    { "liteos", "unknown-liteos", "arm thumb aarch64", "ohos", s_libc, f_elf },
    { "cheriot", "unknown-cheriotrtos", "riscv32", "", 0, f_elf },
    { "qurt", "unknown-qurt", "hexagon", "", s_libc, f_elf },
    { "ps4", "scei-ps4", "x86_64", "", s_libc | s_unix, f_elf },
    { "ps5", "sie-ps5", "x86_64", "", s_libc | s_unix, f_elf },

    { "wasi", "unknown-wasi", "wasm32 wasm64", "", s_libc | s_wasi, f_wasm },
    { "emscripten", "unknown-emscripten", "wasm32 wasm64", "", s_libc | s_unix,
      f_wasm },
    { "none", "unknown-none", NULL, " ilp32", s_bare, f_elf },
};

/* What an ABI has.  */
enum
{
    b_soft = 1,  /* No registers for floats.  */
    b_short = 2, /* Addresses of 32 bits on a processor of 64.  */
    b_elf = 4,   /* Only where files are ELF.  */
    b_musl = 8,
    b_android = 16
};

/* The ABIs on some processors, or on all: what LLVM calls them, and how
   functions call one another if this is not the usual way.  The first line that
   fits counts.  */
static const struct abi
{
    const char *name, *archs, *llvm, *calls;
    uint8_t has;
} abis[] = {
    { "gnu", "arm armeb thumb thumbeb", "gnueabihf", NULL, b_elf },
    { "gnu", "mips64 mips64el", "gnuabi64", NULL, 0 },
    { "gnu", "powerpc64", "gnu", "elfv1", 0 }, /* glibc is older than 2.  */
    { "gnu", NULL, "gnu", NULL, 0 },
    { "gnusf", "arm", "gnueabi", NULL, b_soft },
    { "gnusf", "mips mipsel loongarch64", "gnusf", NULL, b_soft },
    { "gnux32", "x86_64", "gnux32", "", b_short },
    { "gnun32", "mips64 mips64el", "gnuabin32", "n32", b_short },
    { "gnuilp32", "aarch64", "gnu_ilp32", "ilp32", b_short },

    { "musl", "arm armeb thumb thumbeb", "musleabihf", NULL, b_musl },
    { "musl", "mips64 mips64el", "muslabi64", NULL, b_musl },
    { "musl", NULL, "musl", NULL, b_musl },
    { "muslsf", "arm", "musleabi", NULL, b_musl | b_soft },
    { "muslsf", "mips mipsel loongarch64", "muslsf", NULL, b_musl | b_soft },
    { "muslx32", "x86_64", "muslx32", "", b_musl | b_short },
    { "musln32", "mips64 mips64el", "muslabin32", "n32", b_musl | b_short },

    { "android", "arm", "androideabi", NULL, b_android },
    { "android", "x86_64 x86 aarch64 riscv64", "android", NULL, b_android },
    { "ohos", "x86_64 aarch64 arm riscv64 loongarch64", "ohos", NULL, 0 },
    { "mlibc", NULL, "mlibc", NULL, 0 },
    { "ilp32", "aarch64", "gnu_ilp32", "ilp32", b_short },

    { "msvc", NULL, "msvc", NULL, 0 },
    { "cygwin", "x86_64 x86", "cygnus", NULL, 0 },
    { "sim", NULL, "simulator", NULL, 0 },
    { "macabi", "x86_64 aarch64", "macabi", NULL, 0 },
    { "", NULL, "", NULL, 0 },
};

/* The settings.  */

#define at(x) offsetof (struct machine, x)

const struct setting settings[] = {
    { "cpu", NULL, "the processor; `-a list` shows them", at (cpu) },
    { "tune", NULL, "the one that the order of instructions is for",
      at (tune) },
    { "with", NULL,
      "features to use too, such as avx2,bmi2; `-i list` shows them",
      at (with) },
    { "without", NULL, "features not to use", at (without) },
    { "abi", NULL, "how functions call one another, such as lp64d", at (abi) },
    { "float", "hard soft", "whether floats are in registers of their own",
      at (floats) },
    { "code", "tiny small kernel medium large", "how far addresses can be",
      at (code) },
    { "reloc", "static pic", "whether the program can lie anywhere",
      at (reloc) },
    { "system", NULL, "the oldest version of the system, such as 14.0",
      at (system) },
    { "guard", "none branch return full", "what the processor checks of jumps",
      at (guard) },
    { "canary", "none strong all", "which functions watch their stack",
      at (canary) },
    { "frame", "none calls all", "which functions keep a frame pointer",
      at (frame) },
    { "redzone", "yes no", "whether data can lie below the stack",
      at (redzone) },
    { "unwind", "none sync async", "tables to walk up the stack", at (unwind) },
    { "align", "1 2 4 8 16 32 64 128 256", "where functions start",
      at (align) },
    { "vector", "none 128 256 512", "the bits of the vectors that LLVM makes",
      at (vector) },
    { "fuse", "yes no", "whether a * b + c of floats is rounded only once",
      at (fuse) },
    { "llvm", NULL, "options for LLVM, such as -inline-threshold=500",
      at (llvm) },
    { "triple", NULL, "what LLVM calls the target", at (triple) },
    { "stack", NULL, "the bytes of the stack", at (stack) },
    { "script", NULL, "a script for the linker", at (script) },
    { "entry", NULL, "the function that the system starts", at (entry) },
    { "loader", NULL, "what loads the program and its libraries", at (loader) },
    { "icf", "none safe all", "which functions with the same code become one",
      at (icf) },
    { "gc", "yes no", "whether what nobody uses is left out", at (gc) },
    { "strip", "none debug all", "which names are left out", at (strip) },
    { "bind", "lazy now", "when functions of libraries are found", at (bind) },
    { "id", "none fast sha1 uuid", "a number that names the build", at (id) },
    { "soname", NULL, "the name that a library has for programs", at (soname) },
    { "rpath", NULL, "where the program looks for its libraries", at (rpath) },
    { "args", NULL, "arguments for the linker", at (args) },
    { 0 },
};

#undef at

const struct setting *
settingfor (const char *key)
{
    for (const struct setting *s = settings; s->key; s++)
        if (!strcmp (s->key, key))
            return s;

    return NULL;
}

/* Return whether LIST, with spaces between its words, has the N bytes at
   WORD.  */
static bool
haswordof (const char *list, const char *word, size_t n)
{
    for (;;)
    {
        size_t size = strcspn (list, " ");

        if (size == n && !memcmp (list, word, n))
            return true;

        if (!list[size])
            return false;

        list += size + 1;
    }
}

#define hasword(list, word) haswordof (list, word, strlen (word))

bool
isgood (const struct setting *s, const char *value)
{
    return s->choices ? *value && hasword (s->choices, value) : *value;
}

bool
says (const char *value, const char *text)
{
    return value && !strcmp (value, text);
}

const char *
llvmoptions (void)
{
    /* LLVM would round a * b + c once if it knows all three.  */
    return print ("%s%s%s", machine.llvm ? machine.llvm : "",
                  says (machine.fuse, "yes") ? "" : " -disable-fp-call-folding",
                  says (machine.vector, "none")
                      ? " -vectorize-loops=false -vectorize-slp=false"
                      : "");
}

/* Names.  */

/* Return the processor with the N bytes NAME for the system X, or NULL.  */
static const struct arch *
archof (const struct os *x, const char *name, size_t n)
{
    for (const struct arch *a = archs; a < archs + countin (archs); a++)
        if (strlen (a->name) == n && !memcmp (a->name, name, n)
            && (!(a->has & a_apple) || x->has & s_apple)
            && (!(a->has & a_coff) || x->format == f_coff))
            return !x->archs || hasword (x->archs, a->name) ? a : NULL;

    return NULL;
}

/* Return the ABI with the N bytes NAME, if the system X runs on A with it, or
   NULL.  */
static const struct abi *
abiof (const struct os *x, const struct arch *a, const char *name, size_t n)
{
    if (!haswordof (x->abis, name, n))
        return NULL;

    /* Of the systems of Apple, only a simulator runs on other processors.  */
    if ((x->has & s_apple) && !n && a->object == em_x86_64 && x->abis[0] == ' ')
        return NULL;

    for (const struct abi *y = abis; y < abis + countin (abis); y++)
        if (strlen (y->name) == n && !memcmp (y->name, name, n)
            && (!y->archs || hasword (y->archs, a->name))
            && (!(y->has & b_elf) || x->format == f_elf))
            return y;

    return NULL;
}

/* Return the features that programs for A use without a word of anybody.  */
static const char *
featuresof (const struct arch *a, bool issoft)
{
    bool isrisc = a->object == em_riscv;

    /* Here a processor has all by its name, and others have less.  */
    if (machine.cpu
        && (isrisc || a->object == em_arm || a->object == em_loongarch))
        return "";

    return !issoft                     ? a->features
           : isrisc                    ? "+m,+a,+c"
           : a->object == em_loongarch ? "-lasx,-lsx,-d,-f"
                                       : "";
}

/* Return how functions call one another on A with Y.  */
static const char *
callsof (const struct arch *a, const struct abi *y, bool issoft)
{
    if (y->calls)
        return y->calls;

    if (issoft && a->object == em_riscv)
        return a->word == 8 ? "lp64" : "ilp32";

    if (issoft && a->object == em_loongarch)
        return a->word == 8 ? "lp64s" : "ilp32s";

    return a->calls;
}

/* Return what LLVM calls Y on A with X, where it may have no name.  */
static const char *
environment (const struct arch *a, const struct os *x, const struct abi *y)
{
    if (*y->llvm || x->format != f_elf || !a->object)
        return y->llvm;

    if (a->has & a_arm)
        return x->archs || a->has & a_root ? "eabihf" : "eabi";

    return x->archs ? "" : "elf";
}

/* The oldest version of a system that programs run on.  */
static const char *
oldest (const char *os, const struct abi *y)
{
    static const char *const all[][2]
        = { { "macos", "11.0" },   { "ios", "14.0" },
            { "tvos", "14.0" },    { "watchos", "7.0" },
            { "visionos", "1.0" }, { "driverkit", "20.0" },
            { "freebsd", "14" },   { "netbsd", "10" },
            { "solaris", "2.11" }, { "aix", "7.2" } };

    if (y->has & b_android)
        return "24";

    for (size_t i = 0; i < countin (all); i++)
        if (!strcmp (all[i][0], os))
            return all[i][1];

    return "";
}

/* End, as nothing is built for NAME.  */
static void __attribute__ ((noreturn))
unknown (const char *name)
{
    die ("there is no target `%s`; its name is os/arch or os/arch-abi, such as "
         "linux/aarch64-musl, and `-x list` shows them",
         name);
}

void
settarget (const char *name)
{
    const char *slash = strchr (name, '/');
    const struct os *x = NULL;

    if (!slash)
        unknown (name);

    size_t n = strcspn (slash + 1, "-");
    const char *abi = slash[1 + n] ? slash + n + 2 : "";

    for (size_t i = 0; i < countin (systems); i++)
        if (strlen (systems[i].name) == (size_t)(slash - name)
            && !memcmp (systems[i].name, name, slash - name))
            x = systems + i;

    const struct arch *a = x ? archof (x, slash + 1, n) : NULL;

    if (!a)
        unknown (name);

    if (!*abi)
        abi = print ("%.*s", (int)strcspn (x->abis, " "), x->abis);

    const struct abi *y = abiof (x, a, abi, strlen (abi));

    if (!y)
        unknown (name);

    bool issoft = machine.floats ? *machine.floats == 's' : y->has & b_soft;
    const char *version = machine.system ? machine.system : oldest (x->name, y);
    const char *env = environment (a, x, y);
    bool isenv = y->has & b_android;
    const char *llvm = a->llvm;

    /* A processor that somebody names has its own version of ARM.  */
    if (!strcmp (llvm, "armv7") && machine.cpu)
        llvm = "arm";

    target = (target_t){
        .name = print ("%s/%s%s%s", x->name, a->name, *abi ? "-" : "", abi),
        .triple = print ("%s-%s%s%s%s%s", llvm,
                         a->object || x->archs ? x->llvm : "unknown-unknown",
                         isenv ? "" : version, *env ? "-" : "", env,
                         isenv ? version : ""),
        .os = x->name,
        .system = version,
        .arch = a->name,
        .part = a->part,
        .abi = y->name,
        .env = env,
        .cpu = a->cpu,
        .features = featuresof (a, issoft),
        .calls = machine.abi          ? machine.abi
                 : x->format != f_elf ? ""
                                      : callsof (a, y, issoft),
        .format = a->object ? x->format : f_wasm,
        .word = y->has & b_short ? 4 : a->word,
        .atomic = a->atomic,
        .results = a->object == em_x86_64 || a->object == em_aarch64 ? 3 : 2,
        .object = a->object,
        .isbig = a->has & a_big,
        .isx86 = a->object == em_x86_64 || a->object == em_386,
        .hasroot = a->has & a_root && !issoft,
        .hassimd = a->has & a_simd && !issoft,
        .haslibc = x->has & s_libc,
        .ismusl = y->has & b_musl,
        .isandroid = y->has & b_android,
        .isunix = x->has & s_unix,
        .hasthreads = x->has & s_threads,
        .iswindows = x->has & s_windows,
        .islinux = x->has & s_linux,
        .isfreebsd = x->has & s_freebsd,
        .iswasi = x->has & s_wasi,
        .isbare = x->has & s_bare,
    };

    target.ishost = !strcmp (target.name, MELO_HOST);
}

void
printtargets (void)
{
    for (size_t i = 0; i < countin (systems); i++)
        for (size_t k = 0; k < countin (archs); k++)
        {
            const struct os *x = systems + i;
            const struct arch *a = archs + k;

            if (archof (x, a->name, strlen (a->name)) != a)
                continue;

            for (const char *abi = x->abis;; abi++)
            {
                size_t n = strcspn (abi, " ");
                const char *name = print ("%s/%s%s%.*s", x->name, a->name,
                                          n ? "-" : "", (int)n, abi);

                if (abiof (x, a, abi, n))
                    printf ("%s%s\n", name,
                            strcmp (name, MELO_HOST) ? ""
                                                     : "  (this computer)");

                abi += n;

                if (!*abi)
                    break;
            }
        }
}

uint32_t
vectorbytes (void)
{
    return !target.isx86            ? 16
           : cpuhas ("avx512f") > 0 ? 64
           : cpuhas ("avx2") > 0    ? 32
                                    : 16;
}
