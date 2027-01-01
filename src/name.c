/* name.c - Names, and printed text.

   Part of the Melo project, under the MIT License.
   SPDX-License-Identifier: MIT.  */

#include "melo.h"
#include <stdio.h>
#include <string.h>

/* Names.  */

struct name
{
    const char *text;
    uint32_t size;
};

static table (struct name) names;

sym_t
intern (const char *text, size_t size)
{
    uint64_t hash = hashof (text, size, 0) | 1;

    for (;; hash += 2)
    {
        uint32_t *at = mapat (maps + m_names, hash);

        if (!*at)
        {
            char *copy = take (size + 1);

            memcpy (copy, text, size);
            *at = names.n;
            names.at[names.n++] = (struct name){ copy, size };
        }

        struct name *n = names.at + *at;

        if (n->size == size && !memcmp (n->text, text, size))
            return *at;
    }
}

void
namestart (void)
{
#define oneword(name) #name,
    static const char *const all[] = { words (oneword) };
#undef oneword

    reserve (&names);

    for (size_t i = 0; i < sizeof all / sizeof *all; i++)
        symof (all[i]);
}

void
walknames (struct store *w)
{
    walkone (w, &names.n);

    for (uint32_t i = 1; i < names.n; i++)
    {
        walkone (w, &names.at[i].size);
        walktext (w, &names.at[i].text);
    }
}

sym_t
symof (const char *text)
{
    return intern (text, strlen (text));
}

const char *
textof (sym_t s)
{
    return s ? names.at[s].text : "";
}

uint32_t
lenof (sym_t s)
{
    return s ? names.at[s].size : 0;
}

char *
print (const char *format, ...)
{
    va_list args, again;

    va_start (args, format);
    va_copy (again, args);

    int n = vsnprintf (NULL, 0, format, args);
    char *text = take (n + 1);

    vsnprintf (text, n + 1, format, again);
    va_end (args);
    va_end (again);

    return text;
}
