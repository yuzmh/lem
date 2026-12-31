/* target.h - What programs are made for.

   Part of the LEM project, under the MIT License.
   SPDX-License-Identifier: MIT.  */

#ifndef LEM_TARGET_H
#define LEM_TARGET_H

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C"
{
#endif

/* The computer that this compiler runs on.  */
#ifdef __aarch64__
#define LEM_ARCH "aarch64"
#else
#define LEM_ARCH "x86_64"
#endif

#ifdef __GLIBC__
#define LEM_HOST "linux/" LEM_ARCH "-gnu"
#else
#define LEM_HOST "linux/" LEM_ARCH "-musl"
#endif

/* The kinds of object files.  */
enum format
{
    f_elf,
    f_coff,
    f_macho,
    f_wasm,
    f_xcoff,
    f_goff
};

/* One target, whose name is `os/arch` or `os/arch-abi`.  */
struct target
{
    const char *name, *triple; /* As LEM and as LLVM call it.  */
    const char *os, *arch, *abi;
    const char *part;           /* What of LLVM makes its code.  */
    const char *env;            /* What LLVM calls the ABI, or "".  */
    const char *cpu, *features; /* What each such processor has.  */
    const char *calls;          /* The name of its ABI for LLVM, or "".  */
    uint8_t format;
    uint8_t word;    /* The bytes of an address and of a `usize`.  */
    uint8_t atomic;  /* The most bytes of an atomic.  */
    uint8_t results; /* The registers for a result that is no float.  */
    uint16_t object; /* The number of the processor in ELF.  */
    bool isbig;      /* The first byte of a number is its largest.  */
    bool isx86, ishost;
    bool hasroot;       /* An instruction for square roots of f32 and f64.  */
    const char *system; /* The oldest version of it that programs run on.  */
    bool haslibc;       /* There is a library for C.  */
    bool hasthreads;    /* Threads are in a library of their own.  */
    bool ismusl, isandroid;
    bool isunix;
    bool iswindows, islinux, isfreebsd, iswasi;
    bool isbare; /* There is no system.  */
};

typedef struct target target_t;

/* The target of this build, which is this computer at first.  */
extern target_t target;

/* What else somebody can say of the machine and the program for it.  Each is
   NULL or a text.  */
struct machine
{
    const char *cpu, *tune, *with, *without;
    const char *abi, *floats, *code, *reloc, *system;
    const char *guard, *canary, *frame, *redzone, *unwind, *align, *vector;
    const char *llvm, *triple;
    const char *stack, *script, *entry, *loader;
    const char *icf, *gc, *strip, *bind, *id, *soname, *rpath, *args;
};

extern struct machine machine;

/* The settings of `machine`.  CHOICES has all values with spaces between them,
   or is NULL if there are others.  */
struct setting
{
    const char *key, *choices, *what;
    uint16_t at; /* Where it is in `machine`.  */
};

extern const struct setting settings[];

/* Return the setting for KEY, whose end is also a NULL, or NULL.  */
const struct setting *settingfor (const char *key);

/* Return whether VALUE is good for S.  */
bool isgood (const struct setting *s, const char *value);

/* Return where the value of S in the machine M is.  */
#define valueat(m, s) ((const char **)((char *)(m) + (s)->at))

/* Return whether the setting VALUE is there, and is TEXT.  */
bool says (const char *value, const char *text);

/* Return the options for LLVM itself, with spaces between them.  */
const char *llvmoptions (void);

/* Build for the target NAME, or end if there is none.  */
void settarget (const char *name);

/* Print the names of all targets.  */
void printtargets (void);

/* The most bytes that something in memory can have.  */
#define mostsize ((uint64_t)INT64_MAX >> (64 - 8 * target.word))

/* The same behind a reference.  No processor of 64 bits gives a program more
   than 56 bits of them.  */
#define mostmemory (target.word == 8 ? (uint64_t)1 << 56 : mostsize)

#ifdef __cplusplus
}
#endif

#endif /* LEM_TARGET_H */
