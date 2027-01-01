/* lib.c - The standard casks as they are after reading.

   Part of the Melo project, under the MIT License.
   SPDX-License-Identifier: MIT

   Reading `core` and `std` gives the same each time, so it is done once for
   each target and each set of options.  What the compiler knows then goes to a
   file `.mlib`: names, trees, types, items, and the functions that macros ran,
   with their checked MIR.  Nearly all of it are tables whose items name one
   another by numbers, so these files only have to be copied back.  */

#include "tool/tool.h"
#include <stdlib.h>
#include <string.h>

/* The first probe that is one of the standard casks.  */
static uint32_t before;

/* Write or read a body, which can be NULL.  */
static void
walkmir (struct store *w, mir_t **body)
{
    bool is = *body;

    walkone (w, &is);

    if (!is)
        return;

    if (w->isread)
        *body = take (sizeof **body);

    mir_t *m = *body, old = *m;

    walkone (w, m);
    m->program = NULL;

    if (!w->isread)
        m->program = old.program;

    walkvec (w, &m->locals);
    walkvec (w, &m->places);
    walkvec (w, &m->projs);
    walkvec (w, &m->constants);
    walkvec (w, &m->lists);
    walkvec (w, &m->order);
    walkvec (w, &m->blocks);

    for (uint32_t i = 0; i < m->blocks.n; i++)
    {
        walkvec (w, &m->blocks.at[i].stmts);
        walkvec (w, &m->blocks.at[i].from);
    }
}

/* Write or read all.  */
static void
walkall (struct store *w)
{
    walknames (w);
    walktable (w, &files);
    walktable (w, &ints);
    walktable (w, &nodes);
    walktable (w, &lists);
    walktable (w, &types);
    walktable (w, &decls);
    walktable (w, &insts);
    walktable (w, &tables);
    walktable (w, &expansions);
    walktable (w, &niches);

    for (uint32_t i = 1; i < files.n; i++)
    {
        walktext (w, &files.at[i].path);
        walktext (w, &files.at[i].text);
        walkvec (w, &files.at[i].lines);
    }

    for (int i = 0; i < m_last; i++)
        walkmap (w, maps + i);

    walkmods (w);
    walkroles (w);
    walklimits (w);

    for (uint32_t i = 1; i < insts.n; i++)
    {
        walktext (w, &F (i)->name);
        walkmir (w, &F (i)->mir);
        walkmir (w, &F (i)->small);
    }

    uint32_t n = probes.n - before;

    walkone (w, &n);

    for (uint32_t i = 0; i < n; i++)
    {
        const char *path = w->isread ? NULL : probes.at[before + i];

        walktext (w, &path);

        if (w->isread)
            push (&probes, path);
    }
}

/* Return the path of the file for the options KEY.  */
static const char *
pathfor (melokey_t key)
{
    return print (cachepath "/lib/%016" PRIx64 ".mlib", key.a ^ key.b);
}

bool
readlib (melokey_t key)
{
    const char *path = pathfor (key);
    size_t size;
    uint64_t sum;

    before = probes.n;

    if (!isfresh (path, key))
        return false;

    char *bytes = readall (path, &size);

    if (!bytes || size < sizeof sum)
        return false;

    memcpy (&sum, bytes, sizeof sum);

    /* A computer that stops can leave half of a file.  */
    if (sum != hashof (bytes + sizeof sum, size - sizeof sum, size))
    {
        free (bytes);

        return false;
    }

    struct store w
        = { .isread = true, .at = bytes + sizeof sum, .end = bytes + size };

    walkall (&w);

    return true;
}

void
writelib (melokey_t key)
{
    const char *path = pathfor (key);
    struct store w = { 0 };
    uint64_t sum = 0;

    /* These have addresses in them.  */
    if (errors || blobs.n > 1 || gens.n > 1 || asms.n > 1)
        return;

    walkone (&w, &sum);
    walkall (&w);
    sum = hashof (w.out.at + sizeof sum, w.out.n - sizeof sum, w.out.n);
    memcpy (w.out.at, &sum, sizeof sum);

    if (writeall (path, w.out.at, w.out.n))
        savestate (path, key, before);

    vecdrop (&w.out);
}
