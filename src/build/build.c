/* build.c - Makes a program.

   Part of the LEM project, under the MIT License.
   SPDX-License-Identifier: MIT

   Up to its MIR, a program is checked as a whole each time, which takes less
   than to find out what could be left out.  What takes long is LLVM.  So the
   functions are divided into units, and the object file of a unit is kept under
   a key: a hash of all that LLVM gets to see.  If the key is the same, so is
   the file, and nobody has to track what depends on what.  */

#include "build/unit.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

/* Add all functions that those in ALL need.  */
static void
reach (nums_t *all)
{
    nums_t list = { 0 };

    for (uint32_t i = 0; i < all->n; i++)
    {
        list.n = 0;
        callees (F (all->at[i])->mir, &list);

        for (uint32_t k = 0; k < list.n; k++)
        {
            inst_t f = list.at[k];

            if (F (f)->isused)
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

    vecdrop (&list);
}

/* Copy the file FROM to TO.  */
static bool
copyto (const char *from, const char *to)
{
    size_t size;
    char *bytes = readall (from, &size);
    bool good = bytes && writeall (to, bytes, size);

    free (bytes);

    return good;
}

bool
build (const inst_t *roots, uint32_t n, const char *path,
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

        if (T (t)->kind == t_value || (T (t)->kind == t_gen && !T (t)->value))
            continue;

        if (trapped (&trap))
            layout (t);

        untrap (&trap);
    }

    if (errors)
        return false;

    if (options.output == out_mir)
    {
        for (uint32_t i = 0; i < all.n; i++)
            dump (all.at[i]);

        return true;
    }

    divide (&all, roots, n);

    /* The linker has nothing to add to a unit that knows all.  */
    if (w.jobs.n == 1)
        options.lto = lto_none;

    for (uint32_t i = 0; i < all.n; i++)
        keyof_ (all.at[i]);

    /* Each unit has the function that calls it.  */
    inst_t halt = roleof (r_panic) && options.run == run_main
                      ? instof (roleof (r_panic), 0, 0)
                      : 0;
    bool isobject = options.output < out_asm;
    texts_t marks = textsof (&all);
    char *texts = iswhole () ? NULL : writetexts (&marks);
    lemkey_t whole = stamp;
    uint32_t left = 0;

    if (texts)
        keytext (&whole, texts);

    for (uint32_t i = 0; i < w.jobs.n; i++)
    {
        struct job *j = w.jobs.at + i;

        j->key = stamp;
        keynum (&j->key, options.lto);
        keynum (&j->key, halt ? F (halt)->effects & ef_panic ? 2 : 1 : 0);
        j->u = (unit_t){ .own = j->own.at,
                         .nown = j->own.n,
                         .seen = j->seen.at,
                         .nseen = j->seen.n };

        for (uint32_t k = 0; k < j->own.n; k++)
            keyadd (&j->key, &F (j->own.at[k])->key, sizeof (lemkey_t));

        keynum (&j->key, j->own.n);

        for (uint32_t k = 0; k < j->seen.n; k++)
            keyadd (&j->key, &F (j->seen.at[k])->key, sizeof (lemkey_t));

        if (!i)
        {
            j->u.hasmain
                = target.haslibc && (options.output == out_exe || !isobject);
            j->u.roots = roots;
            j->u.nroots = n;

            if (iswhole ())
            {
                j->u.texts = &marks;
                keyadd (&j->key, marks.data.at, marks.data.n);
            }

            for (uint32_t k = 0; k < n; k++)
                keyhead (&j->key, roots[k]);
        }

        j->path = isobject ? cachepath (j->key, "obj") : (char *)path;
        j->isdone = isobject && cachehas (j->path);
        left += !j->isdone;
        keyadd (&whole, &j->key, sizeof j->key);
    }

    for (uint32_t i = 0; i < libraries->n; i++)
        keysym (&whole, libraries->at[i]);

    double ready = now (), made = ready;

    if (left)
    {
        startllvm ();
        onthreads (options.jobs < left ? options.jobs : left, (size_t)64 << 20,
                   work);
        made = now ();
    }

    bool good = true;

    if (isobject)
    {
        /* A program from the same parts is the same.  */
        char *known = statepath (path, false);
        size_t size;
        char *old = readall (known, &size);

        good = old && size > sizeof whole && !memcmp (old, &whole, sizeof whole)
               && !access (path, R_OK);
        free (old);

        if (!good)
        {
            startllvm ();
            unlink (known);
            good = iswhole ()
                       ? copyto (w.jobs.at[0].path, path)
                       : linkall (path, libraries, texts, needshelp (&all));

            chars_t state = { 0 };

            addbytes (&state, &whole, sizeof whole);
            addbytes (&state, path, strlen (path) + 1);

            for (uint32_t i = 0; i < w.jobs.n; i++)
                addbytes (&state, w.jobs.at[i].path,
                          strlen (w.jobs.at[i].path) + 1);

            if (texts)
                addbytes (&state, texts, strlen (texts) + 1);

            if (good)
                writeall (known, state.at, state.n);

            vecdrop (&state);
        }
    }

    if (options.istimed)
        fprintf (stderr,
                 "%8.2f ms  keys of %u functions in %u units\n"
                 "%8.2f ms  LLVM for %u units\n%8.2f ms  linker\n",
                 ready - start, all.n, w.jobs.n, made - ready, left,
                 now () - made);

    vecdrop (&marks.marks);
    vecdrop (&marks.data);
    vecdrop (&all);

    return good;
}
