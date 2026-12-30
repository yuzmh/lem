/* when.c - What a program is built for: #[when(...)].

   Part of the LEM project, under the MIT License.
   SPDX-License-Identifier: MIT

   The parser leaves out what a `when` rules out, so nothing behind it knows of
   it.  A condition is made of names, `name == "text"`, `&&`, `||` and `!`.  */

#include "front/parse.h"
#include <elf.h>
#include <string.h>

/* Return the text that NAME has, or NULL if nothing sets it.  */
static const char *
settingof (const char *name)
{
    static const char *const levels[]
        = { "none", "min", "size", "fast", "max" };

    /* The last -d of a name counts.  */
    for (uint32_t i = options.defines.n; i > 0; i -= 2)
        if (!strcmp (textof (options.defines.at[i - 2]), name))
            return textof (options.defines.at[i - 1]);

    if (!strcmp (name, "target"))
        return target.name;

    if (!strcmp (name, "os"))
        return target.os;

    if (!strcmp (name, "arch"))
        return target.arch;

    if (!strcmp (name, "abi"))
        return target.abi;

    if (!strcmp (name, "word"))
        return target.word == 8 ? "64" : "32";

    if (!strcmp (name, "cpu"))
        return options.cpu;

    if (!strcmp (name, "profile"))
        return levels[options.level];

    bool istrue = (!strcmp (name, "test") && options.run == run_test)
                  || (!strcmp (name, "bench") && options.run == run_bench)
                  || (!strcmp (name, "debug") && options.isdebug)
                  || (!strcmp (name, "unix") && target.isunix)
                  || (!strcmp (name, "libc") && target.haslibc)
                  || (!strcmp (name, "root") && target.hasroot)
                  || !strcmp (name, target.isbig ? "big" : "little");

    return istrue ? "true" : NULL;
}

/* Return the only name in N.  */
static const char *
onename (node_t n)
{
    const tree_t *x = N (n);

    if (x->kind != n_name || x->b || x->c)
        fail (x->pos, "expected a name, such as `os` or `test`");

    return textof (x->a);
}

#ifdef __x86_64__
/* Return whether this processor has the instructions NAME.  */
static bool
hascpu (const char *name)
{
    /* The compiler only takes a constant here.  */
#define try_(text, builtin)                                                    \
    if (!strcmp (name, text))                                                  \
    return __builtin_cpu_supports (builtin)

    try_ ("sse", "sse");
    try_ ("sse2", "sse2");
    try_ ("sse3", "sse3");
    try_ ("ssse3", "ssse3");
    try_ ("sse4_1", "sse4.1");
    try_ ("sse4_2", "sse4.2");
    try_ ("popcnt", "popcnt");
    try_ ("avx", "avx");
    try_ ("avx2", "avx2");
    try_ ("bmi", "bmi");
    try_ ("bmi2", "bmi2");
    try_ ("fma", "fma");
    try_ ("f16c", "f16c");
    try_ ("lzcnt", "lzcnt");
    try_ ("movbe", "movbe");
    try_ ("avx512f", "avx512f");
    try_ ("avx512bw", "avx512bw");
    try_ ("avx512cd", "avx512cd");
    try_ ("avx512dq", "avx512dq");
    try_ ("avx512vl", "avx512vl");
    try_ ("aes", "aes");
    try_ ("pclmul", "pclmul");
    try_ ("sha", "sha");
    try_ ("adx", "adx");
    try_ ("avx512vnni", "avx512vnni");
#undef try_

    return false;
}
#endif

/* Return what the list LIST, such as `+one,-two`, says of NAME: 1 if it has it,
   0 if not, and -1 if it is not there.  */
static int
listed (const char *list, const char *name)
{
    int found = -1;
    size_t n = strlen (name);

    while ((list = strpbrk (list, "+-")))
    {
        bool is = *list++ == '+';

        if (strcspn (list, "+-,") == n && !memcmp (list, name, n))
            found = is;
    }

    return found;
}

/* Return whether the processor of the build has the instructions NAME.  */
static bool
hasset (const char *name, uint32_t pos)
{
    const char *cpu = options.cpu, *more = strchr (cpu, '+');
    int own = listed (more ? more : "", name);

    if (own < 0)
        own = listed (target.features, name);

    if (own >= 0)
        return own;

    /* Only LLVM knows what each processor has, and it is not loaded yet.  */
    if (target.object != EM_X86_64)
        return false;

    /* The levels are those of the processors with these names.  */
    static const struct
    {
        const char *name;
        int level; /* The first one that has it, or 5.  */
    } all[] = {
        { "sse", 1 },        { "sse2", 1 },     { "sse3", 2 },
        { "ssse3", 2 },      { "sse4_1", 2 },   { "sse4_2", 2 },
        { "popcnt", 2 },     { "avx", 3 },      { "avx2", 3 },
        { "bmi", 3 },        { "bmi2", 3 },     { "fma", 3 },
        { "f16c", 3 },       { "lzcnt", 3 },    { "movbe", 3 },
        { "avx512f", 4 },    { "avx512bw", 4 }, { "avx512cd", 4 },
        { "avx512dq", 4 },   { "avx512vl", 4 }, { "aes", 5 },
        { "pclmul", 5 },     { "sha", 5 },      { "adx", 5 },
        { "avx512vnni", 5 },
    };

    size_t size = more ? (size_t)(more - cpu) : strlen (cpu);
    int level = !strcmp (cpu, "x86-64")         ? 1
                : !strncmp (cpu, "x86-64-v", 8) ? cpu[8] - '0'
                                                : 0;

    for (size_t i = 0; i < sizeof all / sizeof *all; i++)
    {
        if (strcmp (all[i].name, name))
            continue;

        if (level)
            return all[i].level <= level;

        if (strncmp (cpu, "native", size))
            fail (pos,
                  "`has` knows x86-64, x86-64-v2 to x86-64-v4 and native, "
                  "but not `%s`",
                  cpu);

#ifdef __x86_64__
        return hascpu (name);
#endif
    }

    fail (pos, "there are no instructions `%s`", name);
}

bool
isgiven (node_t n)
{
    const tree_t *x = N (n);
    const char *text;

    if (x->kind == n_bool)
        return x->a;

    if (x->kind == n_un && x->op == o_not)
        return !isgiven (x->a);

    if (x->kind == n_call && !strcmp (onename (x->a), "has")
        && countof (x->b) == 1)
        return hasset (onename (itemof (x->b, 0)), x->pos);

    if (x->kind != n_bin)
    {
        text = settingof (onename (n));

        return text && strcmp (text, "false") && *text;
    }

    if (x->op == o_both)
        return isgiven (x->a) & isgiven (x->b);

    if (x->op == o_either)
        return isgiven (x->a) | isgiven (x->b);

    if ((x->op != o_eq && x->op != o_ne) || N (x->b)->kind != n_text)
        fail (x->pos, "a `when` knows names, `name == \"text\"`, `&&`, `||` "
                      "and `!`");

    text = settingof (onename (x->a));

    bool issame = text && !strcmp (text, textof (N (x->b)->a));

    return issame == (x->op == o_eq);
}

void
onlywhen (list_t attrs)
{
    if (countof (attrs))
        fail (N (itemof (attrs, 0))->pos, "only `when` can stand here");
}
