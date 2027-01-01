/* when.c - What a program is built for: #[when(...)].

   Part of the Melo project, under the MIT License.
   SPDX-License-Identifier: MIT

   The parser leaves out what a `when` rules out, so nothing behind it knows of
   it.  A condition is made of names, `name == "text"`, `&&`, `||` and `!`.  */

#include "front/parse.h"
#include <string.h>

const char *const levels[] = { "raw", "dev", "min", "max" };

/* Return the text that NAME has, or NULL if nothing sets it.  */
static const char *
settingof (sym_t name)
{
    /* The last -d of a name counts.  */
    for (uint32_t i = options.defines.n; i > 0; i -= 2)
        if (options.defines.at[i - 2] == name)
            return textof (options.defines.at[i - 1]);

    const struct
    {
        sym_t name;
        const char *text;
    } all[] = {
        { name_target, target.name },
        { name_os, target.os },
        { name_arch, target.arch },
        { name_abi, target.abi },
        { name_word, print ("%u", 8 * target.word) },
        { name_cpu, machine.cpu ? machine.cpu : target.cpu },
        { name_profile, levels[options.level] },

#define yes(is) (is) ? "true" : NULL
        { name_test, yes (options.run == run_test && !p.isextern) },
        { name_bench, yes (options.run == run_bench && !p.isextern) },
        { name_debug, yes (options.isdebug) },
        { name_unix, yes (target.isunix) },
        { name_apple, yes (target.format == f_macho) },
        { name_libc, yes (target.haslibc) },
        { name_root, yes (target.hasroot) },
        { name_simd, yes (target.hassimd) },
        { name_big, yes (target.isbig) },
        { name_little, yes (!target.isbig) },
#undef yes
    };

    for (size_t i = 0; i < countin (all); i++)
        if (all[i].name == name)
            return all[i].text;

    return NULL;
}

/* Return the only name in N.  */
static sym_t
onename (node_t n)
{
    const tree_t *x = N (n);

    if (!isident (n))
        fail (x->pos, "expected a name, such as `os` or `test`");

    return x->a;
}

/* Return whether the processor of the build has the feature NAME.  */
static bool
hasset (const char *name, uint32_t pos)
{
    int has = cpuhas (name);

    if (has < 0)
        fail (pos,
              "a processor of the kind %s has no feature `%s`; `-i list` "
              "shows them",
              target.arch, name);

    return has;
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

    if (x->kind == n_call && onename (x->a) == name_has && countof (x->b) == 1)
        return hasset (textof (onename (itemof (x->b, 0))), x->pos);

    if (x->kind != n_bin)
    {
        text = settingof (onename (n));

        return text && strcmp (text, "false") && *text;
    }

    /* A feature is only known to some processors, so what stands before it can
       ask for these.  */
    if (x->op == o_both)
        return isgiven (x->a) && isgiven (x->b);

    if (x->op == o_either)
        return isgiven (x->a) || isgiven (x->b);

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
