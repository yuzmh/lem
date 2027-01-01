/* all.c - Checks all declarations.

   Part of the Melo project, under the MIT License.
   SPDX-License-Identifier: MIT.  */

#include "tool.h"
#include <stdlib.h>
#include <string.h>

/* Compare two names of files.  */
static int
comparenames (const void *a, const void *b)
{
    return strcmp (*(const char *const *)a, *(const char *const *)b);
}

void
loadmore (const cask_t *p, const char *kind, decl_t root)
{
    const char *folder = joined (p->folder, kind);
    folder_t *d = openfolder (folder);
    vec (const char *) files = { 0 };

    push (&probes, folder);
    rootname (textof (p->name), root);

    for (const char *name; d && (name = nextfile (d));)
    {
        const char *dot = strrchr (name, '.');

        if (dot && dot != name && !strcmp (dot, ".me"))
            push (&files, print ("%s", name));
    }

    if (d)
        closefolder (d);

    if (files.n)
        qsort (files.at, files.n, sizeof *files.at, comparenames);

    for (uint32_t i = 0; i < files.n; i++)
    {
        const char *name = files.at[i];

        load (print ("%s/%s", folder, name),
              print ("%s/%.*s", kind, (int)(strrchr (name, '.') - name), name),
              p->feats, false);
    }

    vecdrop (&files);
}

/* Warn if nothing uses D, which only its own cask could.  */
static void
checkused (decl_t d)
{
    static const char *const words[]
        = { [n_fn] = "the function",    [n_struct] = "the struct",
            [n_enum] = "the enum",      [n_type] = "the type",
            [n_const] = "the constant", [n_static] = "the static" };
    static const uint16_t uses[]
        = { name_test, name_bench, name_expose, name_name, name_weak };
    const declinfo_t *i = D (d);

    if (i->isnamed || i->ispub || i->isextern || i->from || !i->node
        || !isours (d) || i->kind >= sizeof words / sizeof *words
        || !words[i->kind] || N (i->node)->ismacro || i->name == name_main)
        return;

    /* Which type a generic function asks is only known when it is used.  */
    if (i->impl && iswanted (i->name))
        return;

    for (size_t k = 0; k < sizeof uses / sizeof *uses; k++)
        if (attrof (i->attrs, uses[k]))
            return;

    unused (i->feats, N (i->node)->pos, words[i->kind], textof (i->name));
}

void
checklib (void)
{
    struct wrong *outer = holder, error = { 0 };

    /* What does not work for this target is an error for who wants it.  */
    holder = &error;

    for (decl_t d = 1; d < decls.n; d++)
    {
        trap_t t;

        if (trapped (&t))
        {
            if (D (d)->kind == n_mod)
                loadlate (d);
            else if (D (d)->kind != n_fn || !countof (D (d)->generics))
                checkdecl (d);
        }

        untrap (&t);
    }

    for (inst_t i = 1; i < insts.n; i++)
    {
        trap_t t;

        if (trapped (&t) && !F (i)->isextern && !F (i)->istried)
            ensure (i, st_done);

        untrap (&t);
    }

    effects ();
    holder = outer;

    /* Functions that call one with an error look right, so make all of them
       again for who uses one.  */
    for (inst_t i = 1; i < insts.n; i++)
        if (F (i)->state == st_bad && !F (i)->istried && !F (i)->isfun)
        {
            forgetlib ();
            break;
        }
}

nums_t
checkall (decl_t root, const char *filter)
{
    nums_t roots = { 0 };
    map_t exposed = { 0 };
    bool istest = options.run != run_main;
    sym_t name = options.run == run_test ? name_test : name_bench;

    for (decl_t d = 1; d < decls.n; d++)
    {
        trap_t t;

        if (!trapped (&t))
        {
            untrap (&t);
            continue;
        }

        /* Of other casks, only what the program needs is checked.  */
        if (isours (d))
            checkdecl (d);

        declinfo_t *i = D (d);
        bool ismain = !istest && i->kind == n_fn && i->mod == root
                      && i->name == name_main && !i->impl;
        bool ismarked = i->kind == n_fn && isours (d)
                        && (attrof (i->attrs, name_test)
                            || attrof (i->attrs, name_bench));

        if (ismain || ismarked)
        {
            const tree_t *x = N (i->node);
            uint32_t pos = x->pos;

            if (countof (i->generics) || countof (x->c))
                fail (pos, "this function has no parameters");

            inst_t f = instof (d, 0, 0);
            type_t r = F (f)->result;

            inst_t whole = ismain ? triedmain (f) : 0;

            if (whole)
                f = whole;
            else if (r != ty_unit && r != ty_never && (r != ty_i32 || ismarked))
                fail (pos, "this function returns nothing%s",
                      ismarked ? "" : ", or an i32");

            if (ismain
                || (istest && attrof (i->attrs, name)
                    && (!filter || strstr (F (f)->name, filter))))
                push (&roots, f);
        }

        /* What ends the program, in place of a text and SIGABRT.  Tests keep
           those, as they look at them.  */
        if (!istest && d == roleof (r_panic))
        {
            inst_t f = instof (d, 0, 0);
            type_t text = typeref (ty_str, false);

            if (countof (F (f)->params) != 1
                || itemof (F (f)->params, 0) != text
                || (F (f)->result != ty_never && F (f)->result != ty_unit))
                fail (N (i->node)->pos, "`#[panic]` is for a `fn(&str)`");

            F (f)->isnamed = true;
            F (f)->name = mangled ('x', "halt");
            push (&roots, f);
        }

        /* Others may call an exposed function.  */
        if (i->kind == n_fn && attrof (i->attrs, name_expose))
        {
            if (countof (i->generics))
                fail (N (i->node)->pos, "what is exposed has nothing in <>");

            inst_t f = instof (d, 0, 0);
            uint32_t *before = mapat (&exposed, symof (F (f)->name));

            if (*before && !F (f)->isweak && !F (*before)->isweak)
                fail (N (i->node)->pos, "`%s` is exposed already, as `%s`",
                      F (f)->name, declpath (F (*before)->decl));

            *before = f;

            if (!istest)
                push (&roots, f);
        }

        untrap (&t);
    }

    /* The functions that these need with their types, and what those need.  One
       thread is faster when it does all for a function at once.  */
    for (inst_t i = 1; i < insts.n; i++)
    {
        trap_t t;

        if (trapped (&t) && !F (i)->isextern && !F (i)->istried
            && !F (i)->kept[0])
            ensure (i, options.jobs > 1 ? st_owned : st_done);

        untrap (&t);
    }

    completeall ();

    /* No function may get lost without a word.  */
    for (inst_t i = 1; i < insts.n && !errors; i++)
        if (F (i)->state == st_bad && !F (i)->istried && !F (i)->isfun)
            report (F (i)->pos, "`%s` has a mistake that `melo` cannot name",
                    F (i)->name);

    for (decl_t d = 1; d < decls.n && !errors; d++)
        checkused (d);

    /* The program comes first.  */
    for (uint32_t i = 0; i < roots.n; i++)
        if (D (F (roots.at[i])->decl)->name == name_main)
        {
            uint32_t first = roots.at[0];

            roots.at[0] = roots.at[i];
            roots.at[i] = first;
        }

    return roots;
}
