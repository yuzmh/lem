/* text.c - The texts of failed checks.

   Part of the Melo project, under the MIT License.
   SPDX-License-Identifier: MIT

   A text has the line of its check.  If units had these, one more line at the
   start of a file would change all units behind it.  So a unit only knows the
   number of a check in its function, and all texts are in one object file.  For
   the usual processors it is so simple that this writes it without LLVM.

   For each function there is a symbol, and behind it the places of its texts:
   text K is from number K to number K + 1.  */

#include "build/unit.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Add zeros to B up to a multiple of SIZE.  */
static void
fill (chars_t *b, uint32_t size)
{
    while (b->n % size)
        push (b, 0);
}

const char *stdplace;

/* Return PATH without the folder of the standard casks, which only makes a
   program larger, and another one on each computer.  */
static const char *
shortof (const char *path)
{
    size_t n = stdplace ? strlen (stdplace) : 0;

    return n && !strncmp (path, stdplace, n) && path[n] == '/' ? path + n + 1
                                                               : path;
}

/* Add the texts of function I to DATA.  Return how many places come first, or 0
   if it has none.  */
static uint32_t
texts (chars_t *data, inst_t i)
{
    const mir_t *m = F (i)->mir;
    nums_t ends = { 0 };
    chars_t all = { 0 };

    push (&ends, 0);

    eachblock (number, m)
    {
        const block_t *b = m->blocks.at + number;

        eachstmt (s, b)
        {
            if (s->check != x_checked)
                continue;

            char line[1024];
            const char *text = reasonof (m, s);
            int n;

            if (s->pos)
            {
                uint32_t at, column;
                const file_t *f = fileat (s->pos, &at, &column);

                n = snprintf (line, sizeof line, "%s:%u:%u: %s\n",
                              shortof (f->path), at, column, text);
            }
            else
                n = snprintf (line, sizeof line, "%s\n", text);

            addbytes (&all, line,
                      n < (int)sizeof line ? n : (int)sizeof line - 1);
            push (&ends, all.n);
        }
    }

    for (uint32_t k = 0; k < ends.n && ends.n > 1; k++)
    {
        /* From where this number itself is, so one address tells all.  */
        uint32_t at = ends.at[k] + (ends.n - k) * sizeof at;

        addbytes (data, &at, sizeof at);
    }

    addbytes (data, all.at, all.n);

    uint32_t n = ends.n > 1 ? ends.n : 0;

    vecdrop (&all);
    vecdrop (&ends);

    return n;
}

texts_t
textsof (const nums_t *all)
{
    texts_t t = { 0 };

    for (uint32_t k = 0; k < all->n; k++)
    {
        fill (&t.data, 4);

        uint32_t at = t.data.n, n = texts (&t.data, all->at[k]);

        if (n)
            push (&t.marks, (mark_t){ mangled ('p', F (all->at[k])->name), at,
                                      t.data.n - at, n });
    }

    return t;
}

char *
writetexts (const texts_t *t)
{
    melokey_t key = stamp;

    keyadd (&key, t->data.at, t->data.n);

    for (uint32_t k = 0; k < t->marks.n; k++)
    {
        keytext (&key, t->marks.at[k].name);
        keynum (&key, t->marks.at[k].at);
    }

    char *path = cachefind (key, "obj"), *made;
    size_t size;

    if (path)
        return path;

    startllvm ();
    w.texts (t, &made, &size);
    path = cachesave (key, "obj", made, size);
    free (made);

    if (!path)
        die ("cannot write to the cache");

    return path;
}
