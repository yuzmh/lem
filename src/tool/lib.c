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

/* The hash in the file that is in use, or 0.  */
static uint64_t sum;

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
    walktable (w, &gens);
    walktable (w, &asms);
    walktable (w, &blobs);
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
        walkmir (w, &F (i)->mir, &F (i)->kept[0]);
        walkmir (w, &F (i)->small, &F (i)->kept[1]);

        /* What still has to be done with a function needs its body.  */
        if (w->isread && F (i)->state != st_done)
            mirof (i);
    }

    for (uint32_t i = 1; i < blobs.n; i++)
    {
        blob_t *b = blobs.at + i;

        if (w->isread)
            b->at = take (b->size + 16);

        walkbytesof (w, b->type, (void *)b->at);
    }

    for (uint32_t i = 1; i < gens.n; i++)
    {
        uint32_t **fields = &gens.at[i].fields, n = gens.at[i].nlocals;

        if (w->isread && *fields)
            *fields = zeros (n, sizeof **fields);

        if (*fields)
            walkbytes (w, *fields, n * sizeof **fields);
    }

    for (uint32_t i = 1; i < asms.n; i++)
    {
        walkvec (w, &asms.at[i].in);
        walkvec (w, &asms.at[i].out);
        walkvec (w, &asms.at[i].ties);
        walkvec (w, &asms.at[i].order);
    }

    walkfuns (w);
}

/* Return the path of the file for the options KEY.  */
static const char *
pathfor (melokey_t key)
{
    return print (cachepath "/lib/%016" PRIx64 ".mlib", key.a ^ key.b);
}

/* What a file begins with.  Behind it are SIZE bytes, then the large tables at
   FROM, and the bodies of functions at BODIES.  SUM is a hash of all but
   those, which have their own.  */
struct head
{
    uint64_t sum, size, from, bodies;
};

/* The file that fits, and its size.  */
static const struct head *found;
static size_t nfound;
static int fromfile;

/* Read what is behind the head H, which comes from FILE unless that is -1.  */
static void
readfrom (const struct head *h, int file)
{
    struct store w = { .isread = true,
                       .at = (const char *)(h + 1),
                       .first = (const char *)h + h->bodies,
                       .pages = (const char *)h + h->from,
                       .file = file,
                       .from = h->from };
    nums_t *all = &options.defines;
    const char *texts[all->n + 1];

    for (uint32_t i = 0; i < all->n; i++)
        texts[i] = textof (all->at[i]);

    w.end = w.at + h->size;
    walkall (&w);

    for (uint32_t i = 0; i < all->n; i++)
        all->at[i] = symof (texts[i]);
}

uint64_t
libsum (melokey_t key)
{
    const char *path = pathfor (key);
    size_t size;
    int file;

    if (sum || !isfresh (path, key))
        return sum;

    const struct head *h = mapfile (path, &size, &file);

    if (h && size >= sizeof *h && h->bodies <= size
        && h->size <= h->bodies - sizeof *h)
    {
        found = h;
        nfound = size;
        fromfile = file;
        sum = h->sum;
    }

    return sum;
}

bool
readlib (melokey_t key)
{
    if (!libsum (key)
        || sum != hashof (&found->size, found->bodies - sizeof sum, nfound))
    {
        sum = 0;

        return false;
    }

    keptfile = pathfor (key);
    readfrom (found, fromfile);

    return true;
}

void
writelib (melokey_t key, uint32_t before)
{
    const char *path = pathfor (key);
    struct store w = { 0 };

    /* Addresses in constants only have all bits for these.  */
    if (target.word == 8)
        checklib ();

    if (errors || (target.word < 8 && blobs.n > 1))
        return;

    walkall (&w);

    struct head h = { .size = w.out.n };
    chars_t all = { 0 };

    addbytes (&all, &h, sizeof h);
    addbytes (&all, w.out.at, w.out.n);
    addzeros (&all, largestpage);
    h.from = addbytes (&all, w.tables.at, w.tables.n);
    h.bodies = addbytes (&all, w.bodies.at, w.bodies.n);
    memcpy (all.at, &h, sizeof h);
    h.sum = hashof (all.at + sizeof h.sum, h.bodies - sizeof h.sum, all.n);
    memcpy (all.at, &h, sizeof h);
    vecdrop (&w.out);
    vecdrop (&w.tables);
    vecdrop (&w.bodies);

    /* Programs only look at this file then.  */
    if (writeall (path, all.at, all.n))
    {
        savestate (path, key, before);
        probes.n = before;
        sum = h.sum;
    }

    /* Go on with what the next one reads, so that all give the same.  */
    keptfile = path;
    readfrom ((const struct head *)all.at, -1);
}
