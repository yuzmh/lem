/* unit.c - Divides functions into units, and compiles these.

   Part of the Melo project, under the MIT License.
   SPDX-License-Identifier: MIT.  */

#include "unit.h"
#include <stdlib.h>
#include <string.h>

struct works w;

/* Where the library is that knows LLVM.  */
static const char *llvmpath;

/* Load what makes machine code, unless that is done, and return NULL.  */
static void *
loadllvm (void *data)
{
    (void)data;
    takelock (l_llvm);

    void *library = w.emit ? NULL : openlibrary (llvmpath);

    if (library)
    {
        w.texts = (write_t)symbolof (library, "melo_texts");
        w.link = (link_t)symbolof (library, "melo_link");
        w.pack = (pack_t)symbolof (library, "melo_pack");
        w.has = (has_t)symbolof (library, "melo_has");
        w.show = (show_t)symbolof (library, "melo_list");
        w.emit = (emit_t)symbolof (library, "melo_emit");
    }

    droplock (l_llvm);

    return NULL;
}

void
startllvm (void)
{
    llvmpath = ownfile ("libmelogen" modulesuffix);
    loadllvm (NULL);

    if (!w.emit)
        die ("cannot load LLVM: %s", libraryerror ());
}

void
expectllvm (void)
{
    llvmpath = ownfile ("libmelogen" modulesuffix);
    inback (loadllvm);
}

int
cpuhas (const char *name)
{
    startllvm ();

    return w.has (name);
}

void
cpulist (bool iscpus)
{
    startllvm ();
    w.show (iscpus);
}

/* Return whether the units are object files, which the cache keeps.  */
static bool
iscached (void)
{
    return options.output < out_asm;
}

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

        if (iscached ())
            j->path = cachesave (j->key, "obj", bytes, size);
        else if (!writeall (j->path, bytes, size))
            j->path = NULL;

        if (!j->path)
            die ("cannot write what LLVM made");

        free (bytes);
    }
}

/* Units have about this many functions if LLVM runs no passes, and if it
   does.  */
#define fewfunctions 48
#define manyfunctions 32

/* Return the module that function I belongs to.  */
static decl_t
homeof (inst_t i)
{
    decl_t d = F (i)->form == i_glue ? T (F (i)->glue)->decl : F (i)->decl;

    return d ? D (d)->mod : F (i)->env.mod ? F (i)->env.mod : 1;
}

/* Return where function I is in the sources.  */
static uint32_t
whereis (const instinfo_t *i)
{
    return i->decl             ? N (D (i->decl)->node)->pos
           : i->form == i_expr ? N (i->expr)->pos
                               : 0;
}

/* Compare the places of two functions in the sources, and then their names.  */
static int
compare (const void *a, const void *b)
{
    const instinfo_t *x = F (*(const inst_t *)a), *y = F (*(const inst_t *)b);
    uint32_t from = whereis (x), to = whereis (y);

    return from != to ? (from > to) - (from < to) : strcmp (x->name, y->name);
}

/* Mark what the functions in LIST call outside of UNIT.  */
static void
sharecalls (const nums_t *list, uint32_t unit)
{
    nums_t all = { 0 };

    for (uint32_t i = 0; i < list->n; i++)
        callees (F (list->at[i])->mir, &all);

    for (uint32_t i = 0; i < all.n; i++)
        if (F (all.at[i])->unit != unit)
            F (all.at[i])->isshared = true;

    vecdrop (&all);
}

/* Return how many statements function I has.  */
static uint32_t
sizeofcode (inst_t i)
{
    const mir_t *m = F (i)->mir;
    uint32_t n = 0;

    for (uint32_t k = 0; k < m->order.n; k++)
        n += m->blocks.at[m->order.at[k]].stmts.n;

    return n;
}

/* Return whether function I is so small that other units get a copy.  */
static bool
issmall (inst_t i)
{
    return F (i)->inlining == in_hint || F (i)->inlining == in_always
           || sizeofcode (i) <= 30;
}

/* How many calls deep the functions of other units are found.  Without an end,
   a change of one function would reach all units.  */
#define mostcalls 3

/* How many statements a unit copies.  Without an end, all other units would
   wait for one that calls many functions.  */
#define mostcopied 700

/* Find the small functions of other units that J calls.  */
static void
lookaround (struct job *j)
{
    map_t known = { 0 };
    uint32_t end = j->own.n, calls = 0, copied = 0;

    for (uint32_t i = 0; i < j->own.n + j->seen.n && copied < mostcopied; i++)
    {
        if (i == end)
        {
            end = j->own.n + j->seen.n;

            if (++calls == mostcalls)
                break;
        }

        inst_t f = i < j->own.n ? j->own.at[i] : j->seen.at[i - j->own.n];
        const mir_t *m = F (f)->mir;

        eachblock (number, m)
        {
            const block_t *b = m->blocks.at + number;

            for (uint32_t s = 0; s < b->stmts.n; s++)
            {
                inst_t to = b->stmts.at[s].fn;

                if (!to || F (to)->isextern
                    || F (to)->unit == F (j->own.at[0])->unit
                    || mapget (&known, to) || !issmall (to))
                    continue;

                *mapat (&known, to) = 1;
                push (&j->seen, to);
                copied += sizeofcode (to);
            }
        }
    }

    mapdrop (&known);
}

bool
iswhole (void)
{
    return options.output >= out_obj;
}

/* Divide the functions in ALL into units.  Neighbors call one another most, so
   they stay together.  A unit ends where the hash of a name says so, and not
   after a number of functions: then one more function only changes its own
   unit, and not all behind it.  */
void
divide (nums_t *all, const inst_t *roots, uint32_t n)
{
    uint32_t many = options.level > l_dev ? manyfunctions : fewfunctions;
    decl_t home = 0;

    /* A program of a few functions is optimized best, and fastest, as one.  */
    if (iswhole () || (options.level > l_dev && all->n <= manyfunctions))
        many = 0;

    qsort (all->at, all->n, sizeof *all->at, compare);

    for (uint32_t i = 0; i < all->n; i++)
    {
        inst_t f = all->at[i];
        struct job *j = w.jobs.n ? w.jobs.at + w.jobs.n - 1 : NULL;
        decl_t mod = homeof (f);
        uint64_t hash = hashof (F (f)->name, strlen (F (f)->name), 7);

        if (!j
            || (many
                && (mod != home || j->own.n >= many * 3 / 2
                    || (j->own.n >= many / 2 && hash % (many / 2) == 0))))
        {
            push (&w.jobs, (struct job){ 0 });
            j = w.jobs.at + w.jobs.n - 1;
        }

        home = mod;
        F (f)->unit = w.jobs.n;
        F (f)->symbol = F (f)->isnamed ? F (f)->name : mangled (0, F (f)->name);
        push (&j->own, f);
    }

    for (uint32_t i = 0; i < n; i++)
        F (roots[i])->isshared = true;

    for (uint32_t i = 0; i < w.jobs.n; i++)
    {
        struct job *j = w.jobs.at + i;

        /* The linker does this better if it optimizes all units.  */
        if (options.level > l_dev && !options.lto && w.jobs.n > 1)
            lookaround (j);

        sharecalls (&j->own, i + 1);
        sharecalls (&j->seen, i + 1);
    }
}
