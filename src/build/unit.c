/* unit.c - Divides functions into units, and compiles these.

   Part of the LEM project, under the MIT License.
   SPDX-License-Identifier: MIT.  */

#include "build/unit.h"
#include <dlfcn.h>
#include <stdlib.h>
#include <string.h>

struct works w;

/* Load the library that knows LLVM.  */
void
startllvm (void)
{
    if (w.emit)
        return;

    void *library = dlopen (ownfile ("liblemgen.so"), RTLD_NOW | RTLD_LOCAL);

    if (!library)
        die ("cannot load LLVM: %s", dlerror ());

    w.emit = (emit_t)dlsym (library, "lem_emit");
    w.link = (link_t)dlsym (library, "lem_link");
    w.pack = (pack_t)dlsym (library, "lem_pack");

    if (!w.emit || !w.link || !w.pack)
        die ("liblemgen.so is damaged");
}

/* Make object files until there are no more to make.  */
void *
work (void *data)
{
    (void)data;

    for (;;)
    {
        uint32_t i = __atomic_fetch_add (&w.next, 1, __ATOMIC_RELAXED);

        if (i >= w.jobs.n)
            return NULL;

        struct job *j = w.jobs.at + i;
        char *bytes;
        size_t size;

        if (j->isdone)
            continue;

        w.emit (&j->u, &bytes, &size);

        if (!writeall (j->path, bytes, size))
            die ("cannot write %s", j->path);

        free (bytes);
    }
}

/* Units have about this many functions in a build for development, and in one
   for release.  */
#define fewfunctions 48
#define manyfunctions 64

/* Return the module that function I belongs to.  */
static decl_t
homeof (inst_t i)
{
    decl_t d = F (i)->decl             ? F (i)->decl
               : T (F (i)->glue)->decl ? T (F (i)->glue)->decl
                                       : 0;

    return d ? D (d)->mod : 1;
}

/* Compare the names of two functions.  */
static int
comparenames (const void *a, const void *b)
{
    return strcmp (F (*(const inst_t *)a)->name, F (*(const inst_t *)b)->name);
}

/* Divide the functions in ALL into units.  */
void
divide (const nums_t *all)
{
    map_t counts = { 0 }, units = { 0 };
    uint32_t many = options.level > l_minimal ? manyfunctions : fewfunctions;

    /* These are one text for people.  */
    if (options.output == out_asm || options.output == out_llvm)
        many = UINT32_MAX;

    for (uint32_t i = 0; i < all->n; i++)
        ++*mapat (&counts, homeof (all->at[i]) + 1);

    for (uint32_t i = 0; i < all->n; i++)
    {
        inst_t f = all->at[i];
        uint32_t home = many == UINT32_MAX ? 0 : homeof (f),
                 n = mapget (&counts, home + 1), parts = 1;

        /* A function stays in its part when others come and go.  */
        while (n / parts > many)
            parts *= 2;

        uint64_t part = hashof (F (f)->name, strlen (F (f)->name), 7) % parts;
        uint32_t *at = mapat (&units, (uint64_t)(home + 1) << 32 | part);

        if (!*at)
        {
            push (&w.jobs, (struct job){ 0 });
            *at = w.jobs.n;
        }

        F (f)->unit = *at;
        push (&w.jobs.at[*at - 1].own, f);
    }

    /* The order must not depend on who is called first.  */
    for (uint32_t i = 0; i < w.jobs.n; i++)
        qsort (w.jobs.at[i].own.at, w.jobs.at[i].own.n, sizeof (inst_t),
               comparenames);

    free (counts.keys);
    free (counts.values);
    free (units.keys);
    free (units.values);
}

/* Return whether function I is so small that other units get a copy.  */
static bool
issmall (inst_t i)
{
    const mir_t *m = F (i)->mir;
    uint32_t n = 0;

    if (F (i)->isinline)
        return true;

    for (uint32_t k = 0; k < m->order.n; k++)
        n += m->blocks.at[m->order.at[k]].stmts.n;

    return n <= 40;
}

/* How many calls deep the functions of other units are found.  Without an end,
   a change of one function would reach all units.  */
#define mostcalls 3

/* Find the small functions of other units that J calls.  */
void
lookaround (struct job *j)
{
    map_t known = { 0 };
    uint32_t end = j->own.n, calls = 0;

    for (uint32_t i = 0; i < j->own.n + j->seen.n; i++)
    {
        if (i == end)
        {
            end = j->own.n + j->seen.n;

            if (++calls == mostcalls)
                break;
        }

        inst_t f = i < j->own.n ? j->own.at[i] : j->seen.at[i - j->own.n];
        const mir_t *m = F (f)->mir;

        for (uint32_t k = 0; k < m->order.n; k++)
        {
            const block_t *b = m->blocks.at + m->order.at[k];

            for (uint32_t s = 0; s < b->stmts.n; s++)
            {
                inst_t to = b->stmts.at[s].fn;

                if (!to || F (to)->isextern
                    || F (to)->unit == F (j->own.at[0])->unit
                    || mapget (&known, to) || !issmall (to))
                    continue;

                *mapat (&known, to) = 1;
                push (&j->seen, to);
            }
        }
    }

    free (known.keys);
    free (known.values);
}
