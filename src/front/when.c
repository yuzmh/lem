/* when.c - What a program is built for: #[when(...)].

   Part of the LEM project, under the MIT License.
   SPDX-License-Identifier: MIT

   The parser leaves out what a `when` rules out, so nothing behind it knows of
   it.  A condition is made of names, `name == "text"`, `&&`, `||` and `!`.  */

#include "front/parse.h"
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
        return target.word == 8 ? "64" : target.word == 4 ? "32" : "16";

    if (!strcmp (name, "cpu"))
        return machine.cpu ? machine.cpu : target.cpu;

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

/* Return whether the processor of the build has the feature NAME.  */
static bool
hasset (const char *name, uint32_t pos)
{
    int has = cpuhas (name);

    if (has < 0)
        fail (pos,
              "a processor of the kind %s has no feature `%s`; `lem features` "
              "lists them",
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

    if (x->kind == n_call && !strcmp (onename (x->a), "has")
        && countof (x->b) == 1)
        return hasset (onename (itemof (x->b, 0)), x->pos);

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
