/* last.c - The passes at the end, on all threads.

   Part of the Melo project, under the MIT License.
   SPDX-License-Identifier: MIT

   Once the borrows of a function are checked, nothing else about it depends on
   other functions.  So `ssa`, the proofs and what follows run for many of them
   at once.  They change the MIR of their function, and share three things: the
   layouts of types, which have a lock, the answers of Z3, which have another
   one, and errors, which wait until all threads are done.  So what `melo` says
   does not depend on which thread was first.  */

#include "gen/gen.h"

/* A thread takes this many functions at once.  */
#define some 16

/* The functions to do, the next one, and the errors in them.  */
static struct
{
    nums_t all;
    uint32_t next;
    struct wrong *errors;
} work;

void
improve (mir_t *m)
{
    bool isnew = unpack (m);

    /* With its own passes, LLVM makes programs without this that are as fast.
     */
    if (options.level == l_dev)
        isnew |= places (m);

    if (isnew)
    {
        ssa (m);
        findvalues (m);
    }

    sweep (m);
}

void
complete (inst_t i)
{
    instinfo_t *f = F (i);

    straighten (f->mir);
    ssa (f->mir);
    findvalues (f->mir);
    prove (i);

    /* This comes after the proofs, so that they are the same in each profile
       and for `melo check`, which does not need the rest.  */
    if (options.output != out_none || ismakinglib)
    {
        improve (f->mir);
        f->isbetter = true;
    }

    /* The type of a generator tells its parts by the numbers of its locals.  */
    if (!f->maker)
        tidy (f->mir);

    f->state = st_done;
}

/* Take functions until there are none.  */
static void *
runs (void *data)
{
    for (;;)
    {
        uint32_t from = __atomic_fetch_add (&work.next, some, __ATOMIC_RELAXED);

        for (uint32_t k = from; k < from + some && k < work.all.n; k++)
        {
            trap_t t;

            holder = work.errors + k;

            /* What it does is asked while its MIR is in the cache of this
               processor.  */
            if (trapped (&t))
            {
                complete (work.all.at[k]);
                owneffects (work.all.at[k]);
            }

            untrap (&t);
        }

        if (from >= work.all.n)
        {
            tellcalls ();

            return data;
        }
    }
}

void
completeall (void)
{
    work.next = work.all.n = 0;

    /* The body of a generator becomes other functions first.  */
    for (inst_t i = 1; i < insts.n; i++)
        if (F (i)->state == st_owned && !(F (i)->maker && F (i)->part == g_body)
            && !F (i)->istried)
            push (&work.all, i);

    work.errors = zeros (work.all.n + 1, sizeof *work.errors);

    uint32_t most = work.all.n / some;

    /* What `-c` shows has the order of the functions.  */
    if (most <= 1 || options.jobs <= 1 || options.ischecks)
        runs (NULL);
    else if (!onthreads (options.jobs < most ? options.jobs : most,
                         (size_t)512 << 20, runs))
        die ("cannot start a thread");

    holder = NULL;

    for (uint32_t k = 0; k < work.all.n; k++)
    {
        inst_t i = work.all.at[k];
        const struct wrong *e = work.errors + k;

        if (F (i)->state == st_done)
            continue;

        F (i)->state = st_bad;
        report (e->pos, "%s", e->text);
        tellmacro (F (i)->decl);
    }

    done (work.errors);
}
