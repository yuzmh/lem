/* feat.c - Features and attributes.

   Part of the LEM project, under the MIT License.
   SPDX-License-Identifier: MIT.  */

#include "item/part.h"
#include <string.h>

/* Features.  */

const char *const featnames[numfeatures] = {
#define x(name) #name,
    featurelist (x)
#undef x
};

uint32_t
featset (node_t a)
{
    uint32_t set = 0;

    each (x, N (a)->b)
    {
        const char *name
            = N (x)->kind == n_name && !N (x)->c ? textof (N (x)->a) : "";
        uint32_t one = !strcmp (name, "unsafe") ? f_unsafe : 0;

        for (int i = 0; i < numfeatures; i++)
            if (!strcmp (featnames[i], name))
                one = bit (i);

        if (!one)
            fail (N (x)->pos, "there is no feature with this name");

        set |= one;
    }

    return set;
}

/* Print the first feature in SET.  */
static const char *
firstof (uint32_t set)
{
    return featnames[__builtin_ctz (set)];
}

feats_t
scoped (feats_t f, list_t attrs)
{
    each (a, attrs)
    {
        const char *name = textof (N (a)->a);

        if (!strcmp (name, "enable"))
        {
            uint32_t set = featset (a);

#ifndef __x86_64__
            if (set & bit (i_f80))
                fail (N (a)->pos, "this processor has no f80");
#endif

            if (set & f.locked)
                fail (N (a)->pos, "`%s` is forbidden by a scope around this",
                      firstof (set & f.locked));

            f.on |= set;
        }
        else if (!strcmp (name, "disable"))
            f.on &= ~featset (a);
        else if (!strcmp (name, "forbid"))
        {
            uint32_t set = featset (a);

            f.on &= ~set;
            f.locked |= set;
        }
    }

    return f;
}

void
needs (feats_t f, uint32_t want, uint32_t pos)
{
    uint32_t left = want & ~f.on;

    if (left)
        fail (pos, "`%s` is %s here", firstof (left),
              left & f.locked ? "forbidden" : "not enabled");
}

/* Attributes.  */

node_t
attrof (list_t attrs, const char *name)
{
    each (a, attrs) if (!strcmp (textof (N (a)->a), name)) return a;

    return 0;
}

/* Fail if there is an attribute in ATTRS that nobody would read.  */
void
checkattrs (list_t attrs)
{
    static const char *const known[]
        = { "align",    "bench",  "cold",   "derive", "disable",  "enable",
            "export",   "forbid", "inline", "inv",    "no_alloc", "no_panic",
            "noinline", "open",   "post",   "pre",    "pure",     "repr",
            "test",     "try",    "unsafe" };

    each (a, attrs)
    {
        bool good = false;

        for (size_t i = 0; i < sizeof known / sizeof *known; i++)
            good |= !strcmp (known[i], textof (N (a)->a));

        if (!good)
            fail (N (a)->pos, "there is no attribute `%s`", textof (N (a)->a));
    }
}
