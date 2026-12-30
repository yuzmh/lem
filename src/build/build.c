/* build.c - Makes a program.

   Part of the LEM project, under the MIT License.
   SPDX-License-Identifier: MIT

Up to its MIR, a program is checked as a whole each time, which takes less
   than to find out what could be left out.  What takes long is LLVM.  So the
   functions are divided into units, and the object file of a unit is kept under
   a key: a hash of all that LLVM gets to see.  If the key is the same, so is
   the file, and nobody has to track what depends on what.  */

#include "build/unit.h"
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

/* Add all functions that those in ALL need.  */
static void
reach (nums_t *all)
{
    for (uint32_t i = 0; i < all->n; i++)
    {
        const mir_t *m = F (all->at[i])->mir;

        for (uint32_t k = 0; k < m->order.n; k++)
        {
            const block_t *b = m->blocks.at + m->order.at[k];

            for (uint32_t j = 0; j < b->stmts.n; j++)
            {
                inst_t f = b->stmts.at[j].fn;

                if (!f || F (f)->isused)
                    continue;

                F (f)->isused = true;

                trap_t t;

                if (trapped (&t))
                    ensure (f, st_done);

                untrap (&t);

                if (!F (f)->isextern && F (f)->state == st_done)
                    push (all, f);
            }
        }
    }
}

bool
build (const inst_t *roots, uint32_t n, const char *output,
       const nums_t *libraries)
{
    nums_t all = { 0 };
    double start = now ();

    for (uint32_t i = 0; i < n; i++)
        if (!F (roots[i])->isused)
        {
            F (roots[i])->isused = true;
            push (&all, roots[i]);
        }

    reach (&all);
    effects ();

    /* The threads only read, so all layouts must be known.  */
    for (type_t t = 1; t < types.n; t++)
    {
        trap_t trap;

        if (T (t)->kind != t_value && trapped (&trap))
            layout (t);

        if (T (t)->kind != t_value)
            untrap (&trap);
    }

    if (errors)
        return false;

    if (options.isdumped)
        for (uint32_t i = 0; i < all.n; i++)
            dump (all.at[i]);

    for (uint32_t i = 0; i < all.n; i++)
        keyof_ (all.at[i]);

    divide (&all);

    lemkey_t whole = stamp;
    uint32_t left = 0;

    for (uint32_t i = 0; i < w.jobs.n; i++)
    {
        struct job *j = w.jobs.at + i;

        if (options.isrelease)
            lookaround (j);

        j->key = stamp;
        j->u = (unit_t){ .own = j->own.at,
                         .nown = j->own.n,
                         .seen = j->seen.at,
                         .nseen = j->seen.n,
                         .isrelease = options.isrelease,
                         .isprinted = options.isllvm };

        for (uint32_t k = 0; k < j->own.n; k++)
            keyadd (&j->key, &F (j->own.at[k])->key, sizeof (lemkey_t));

        keynum (&j->key, j->own.n);

        for (uint32_t k = 0; k < j->seen.n; k++)
            keyadd (&j->key, &F (j->seen.at[k])->key, sizeof (lemkey_t));

        if (!i)
        {
            j->u.hasmain = true;
            j->u.istest = options.istest;
            j->u.tests = roots;
            j->u.ntests = n;
            keynum (&j->key, options.istest);

            for (uint32_t k = 0; k < n; k++)
                keyhead (&j->key, roots[k]);
        }

        j->path = pathof_ (j->key, "o");
        j->isdone = !options.isllvm && !access (j->path, R_OK);
        left += !j->isdone;
        keyadd (&whole, &j->key, sizeof j->key);
    }

    for (uint32_t i = 0; i < libraries->n; i++)
        keyadd (&whole, textof (libraries->at[i]), lenof (libraries->at[i]));

    double ready = now (), made = ready;

    if (left)
    {
        unsigned count = options.jobs < left ? options.jobs : left;
        pthread_t threads[count];
        pthread_attr_t how;

        startllvm ();
        pthread_attr_init (&how);
        pthread_attr_setstacksize (&how, (size_t)64 << 20);

        for (unsigned i = 0; i < count; i++)
            if (pthread_create (threads + i, &how, work, NULL))
                die ("cannot start a thread");

        for (unsigned i = 0; i < count; i++)
            pthread_join (threads[i], NULL);

        made = now ();
    }

    /* A program from the same parts is the same.  */
    char *known = print ("%s.key", output);
    size_t size;
    char *old = readall (known, &size);
    bool good = old && size == sizeof whole && !memcmp (old, &whole, size)
                && !access (output, X_OK);

    free (old);

    if (!good)
    {
        startllvm ();
        unlink (known);
        good = linkall (output, libraries);

        if (good)
            writeall (known, &whole, sizeof whole);
    }

    if (options.istimed)
        fprintf (stderr,
                 "%8.2f ms  keys of %u functions in %u units\n"
                 "%8.2f ms  LLVM for %u units\n%8.2f ms  linker\n",
                 ready - start, all.n, w.jobs.n, made - ready, left,
                 now () - made);

    free (all.at);

    return good;
}
