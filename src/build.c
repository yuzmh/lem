/* build.c - Makes a program.

   Part of the Melo project, under the MIT License.
   SPDX-License-Identifier: MIT

   Up to its MIR, a program is checked as a whole each time, which takes less
   than to find out what could be left out.  What takes long is LLVM.  So the
   functions are divided into units, and the object file of a unit is kept under
   a key: a hash of all that LLVM gets to see.  If the key is the same, so is
   the file, and nobody has to track what depends on what.  */

#include "unit.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Add all functions that those in ALL need.  */
static void
reach (nums_t *all)
{
    nums_t list = { 0 };

    for (uint32_t i = 0; i < all->n; i++)
    {
        list.n = 0;
        callees (mirof (all->at[i]), &list);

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

/* Return a hash of the program at PATH, or 0.  */
static uint64_t
sumofprogram (const char *path)
{
    size_t size;
    char *bytes = readall (path, &size);
    uint64_t sum = bytes ? hashof (bytes, size, 1) : 0;

    free (bytes);

    return sum;
}

/* Return whether KNOWN says that the program at PATH has the key KEY.  */
static bool
issame (const char *known, const melokey_t *key, const char *path)
{
    size_t size;
    char *text = readall (known, &size);
    struct made old = { 0 };

    if (text && size > sizeof old)
        memcpy (&old, text, sizeof old);

    free (text);

    return !memcmp (&old.key, key, sizeof *key) && old.sum
           && old.sum == sumofprogram (path);
}

/* Write to KNOWN what the program at PATH with the key KEY was made from.  */
static void
remember (const char *known, const melokey_t *key, const char *path,
          const char *texts)
{
    struct made new = { *key, sumofprogram (path) };
    chars_t all = { 0 };

    addbytes (&all, &new, sizeof new);
    addbytes (&all, path, strlen (path) + 1);

    for (uint32_t i = 0; i < w.jobs.n; i++)
        addbytes (&all, w.jobs.at[i].path, strlen (w.jobs.at[i].path) + 1);

    if (texts)
        addbytes (&all, texts, strlen (texts) + 1);

    writeall (known, all.at, all.n);
    vecdrop (&all);
}

bool
isprogram (const inst_t *roots, uint32_t n)
{
    return options.run != run_main
           || (n && D (F (roots[0])->decl)->name == name_main);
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

    /* The threads only read, so all layouts must be known.  Those that cannot
       be only were tried.  */
    istrial = true;

    for (type_t t = 1; t < types.n; t++)
    {
        trap_t trap;

        decl_t d = T (t)->decl;

        /* A name in an error stands for the type with all arguments.  */
        if (T (t)->kind == t_value
            || (d && countof (D (d)->generics) > countof (T (t)->args)))
            continue;

        if (trapped (&trap))
            layout (t);

        untrap (&trap);
    }

    istrial = false;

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
    melokey_t whole = stamp;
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
            keyadd (&j->key, &F (j->own.at[k])->key, sizeof (melokey_t));

        keynum (&j->key, j->own.n);

        for (uint32_t k = 0; k < j->seen.n; k++)
            keyadd (&j->key, &F (j->seen.at[k])->key, sizeof (melokey_t));

        if (!i)
        {
            j->u.hasmain = target.haslibc && isprogram (roots, n)
                           && (options.output == out_exe || !isobject);
            j->u.roots = roots;
            j->u.nroots = n;

            if (iswhole ())
            {
                j->u.texts = &marks;
                keyadd (&j->key, marks.data.at, marks.data.n);
            }

            keynum (&j->key, roleof (r_args) != 0);

            for (uint32_t k = 0; k < n; k++)
                keyhead (&j->key, roots[k]);
        }

        j->path = (char *)path;
        keyadd (&whole, &j->key, sizeof j->key);
    }

    for (uint32_t i = 0; i < libraries->n; i++)
        keysym (&whole, libraries->at[i]);

    double ready = now (), made = ready;

    /* A program from the same parts is the same, if nobody changed it.  */
    char *known = isobject ? statepath (path, false) : NULL;
    bool good = known && issame (known, &whole, path);

    for (uint32_t i = 0; !good && i < w.jobs.n; i++)
    {
        struct job *j = w.jobs.at + i;

        if (isobject)
            j->path = cachefind (j->key, "obj");

        j->isdone = isobject && j->path;
        left += !j->isdone;
    }

    if (left)
    {
        startllvm ();
        if (!onthreads (options.jobs < left ? options.jobs : left,
                        (size_t)64 << 20, work))
            die ("cannot start a thread");
        made = now ();
    }

    if (isobject && !good)
    {
        startllvm ();
        remove (known);
        good = iswhole () ? copyto (w.jobs.at[0].path, path)
                          : linkall (path, libraries, texts, needshelp (&all));

        if (good)
            remember (known, &whole, path, texts);
    }

    good |= !isobject;

    if (options.istimed)
        fprintf (stderr,
                 "%8.2f ms  keys of %u functions in %u units\n"
                 "%8.2f ms  LLVM for %u units\n%8.2f ms  linker%s\n",
                 ready - start, all.n, w.jobs.n, made - ready, left,
                 now () - made, options.lto ? " and LTO" : "");

    vecdrop (&marks.marks);
    vecdrop (&marks.data);
    vecdrop (&all);

    return good;
}
