/* build.c - Effects, units, the cache and the linker.

   Part of the LEM project, under the MIT License.
   SPDX-License-Identifier: MIT

   Up to its MIR, a program is checked as a whole each time, which takes less
   than to find out what could be left out.  What takes long is LLVM.  So the
   functions are divided into units, and the object file of a unit is kept under
   a key: a hash of all that LLVM gets to see.  If the key is the same, so is
   the file, and nobody has to track what depends on what.  */

#define _GNU_SOURCE
#include "lem.h"
#include <dlfcn.h>
#include <errno.h>
#include <glob.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

const char *cachedir;
lemkey_t stamp;

/* The cache.  */

/* Return the path of the file for KEY.  */
static char *
pathof_ (lemkey_t key, const char *kind)
{
    return print ("%s/%016" PRIx64 "%016" PRIx64 ".%s", cachedir, key.a, key.b,
                  kind);
}

char *
cacheload (lemkey_t key, const char *kind, size_t *size)
{
    return cachedir ? readall (pathof_ (key, kind), size) : NULL;
}

void
cachesave (lemkey_t key, const char *kind, const void *bytes, size_t size)
{
    /* Without the cache all works too, only slower.  */
    if (cachedir)
        writeall (pathof_ (key, kind), bytes, size);
}

/* Return the path of the file NAME that belongs to the compiler.  */
static const char *
ownfile (const char *name)
{
    char path[4096];
    ssize_t n = readlink ("/proc/self/exe", path, sizeof path - 1);

    if (n <= 0)
        die ("cannot find the folder of lem");

    path[n] = 0;
    *strrchr (path, '/') = 0;

    char *near = print ("%s/%s", path, name);

    return access (near, R_OK) ? print ("%s/../lib/%s", path, name) : near;
}

/* Add the file at PATH to the stamp.  */
static void
stampfile (const char *path)
{
    size_t size;
    char *bytes = readall (path, &size);

    if (bytes)
        keyadd (&stamp, bytes, size);

    free (bytes);
}

void
setstamp (void)
{
    struct stat info;

    stampfile ("/proc/self/exe");
    stampfile (ownfile ("liblemgen.so"));

    /* LLVM is large, so its size and its time have to do.  */
    if (!stat (LEM_LLVM, &info))
    {
        keynum (&stamp, info.st_size);
        keynum (&stamp, info.st_mtim.tv_sec);
        keynum (&stamp, info.st_mtim.tv_nsec);
    }

    keynum (&stamp, options.isrelease);
}

/* Effects.  */

/* Return whether PLACE is behind a reference or a pointer.  */
static bool
isoutside (const mir_t *m, uint32_t place)
{
    const place_t *p = m->places.at + place;

    for (uint32_t i = 0; i < p->n; i++)
        if (m->projs.at[p->first + i].kind == p_deref)
            return true;

    return false;
}

/* Return what function I does itself, and add those it calls.  */
static uint8_t
owneffects (inst_t i)
{
    const mir_t *m = F (i)->mir;
    uint8_t all = 0;

    for (uint32_t k = 0; k < m->order.n; k++)
    {
        const block_t *b = m->blocks.at + m->order.at[k];

        for (uint32_t j = 0; j < b->stmts.n; j++)
        {
            const stmt_t *s = b->stmts.at + j;

            if (s->check == x_checked)
                all |= ef_panic;

            if (s->dst && isoutside (m, s->dst))
                all |= ef_write;

            if (s->fn)
                all |= F (s->fn)->effects;
        }
    }

    return all;
}

/* Fail if an attribute of I promises something else.  */
static void
promises (inst_t i)
{
    static const struct
    {
        const char *name, *text;
        uint8_t set;
    } all[] = {
        { "pure", "change memory of others", ef_write | ef_other },
        { "no_alloc", "allocate memory", ef_alloc },
        { "no_panic", "end the program", ef_panic },
    };

    decl_t d = F (i)->decl;

    for (int k = 0; d && k < 3; k++)
    {
        node_t a = attrof (D (d)->attrs, all[k].name);

        if (!a || !(F (i)->effects & all[k].set))
            continue;

        report (N (a)->pos, "`%s` may %s", F (i)->name, all[k].text);

        const mir_t *m = F (i)->mir;

        for (uint32_t b = 0; b < m->order.n; b++)
        {
            const block_t *x = m->blocks.at + m->order.at[b];

            for (uint32_t j = 0; j < x->stmts.n; j++)
                if (x->stmts.at[j].fn
                    && F (x->stmts.at[j].fn)->effects & all[k].set)
                {
                    note (x->stmts.at[j].pos, "through this call of `%s`",
                          F (x->stmts.at[j].fn)->name);
                    return;
                }
        }

        return;
    }
}

void
effects (void)
{
    for (bool isnew = true; isnew;)
    {
        isnew = false;

        for (inst_t i = insts.n; i-- > 1;)
            if (F (i)->state == st_done && F (i)->mir)
            {
                uint8_t all = owneffects (i);

                isnew |= all != F (i)->effects;
                F (i)->effects = all;
            }
    }

    for (inst_t i = 1; i < insts.n; i++)
        if (F (i)->state == st_done && F (i)->mir)
            promises (i);
}

/* Keys.  */

struct keying
{
    lemkey_t *k;
    const mir_t *m;
};

/* Add PLACE to a key.  */
static void
keyplace (struct keying *x, uint32_t place)
{
    const place_t *p = x->m->places.at + place;

    keynum (x->k, p->local);
    keynum (x->k, p->n);

    for (uint32_t i = 0; i < p->n; i++)
        keyadd (x->k, x->m->projs.at + p->first + i, sizeof (proj_t));
}

/* Add the operand O to a key.  */
static void
keyopnd (mir_t *m, opnd_t *o, void *data)
{
    struct keying *x = data;

    keynum (x->k, kindof (*o));

    if (kindof (*o) == v_copy || kindof (*o) == v_move)
        keyplace (x, indexof (*o));
    else if (kindof (*o) == v_const)
    {
        const constant_t *c = m->constants.at + indexof (*o);
        uint32_t b = c->kind == c_blob     ? c->a
                     : c->kind == c_static ? valueof (c->a)
                                           : 0;

        keynum (x->k, c->kind);
        keynum (x->k, T (c->type)->hash);
        keyadd (x->k, &c->bits, sizeof c->bits);

        if (c->kind == c_text)
            keyadd (x->k, textof (c->a), lenof (c->a));

        /* A text in a static is an address, so its bytes count.  */
        if (c->kind == c_static && T (baseof (D (c->a)->type))->kind == t_ref)
        {
            uint64_t text[2];

            memcpy (text, blobs.at[b].at, sizeof text);
            keyadd (x->k, (const char *)(uintptr_t)text[0], text[1]);
        }
        else if (b)
            keyadd (x->k, blobs.at[b].at, blobs.at[b].size);

        /* Its name has the number of the blob.  */
        if (c->kind == c_static)
            keynum (x->k, b);
    }
}

/* Add what a caller of I sees to K.  */
static void
keyhead (lemkey_t *k, inst_t i)
{
    const instinfo_t *f = F (i);

    keyadd (k, f->name, strlen (f->name));
    keynum (k, T (f->result)->hash);
    keynum (k, f->effects | f->isextern << 8 | f->isinline << 9);

    if (f->decl)
        keynum (k, (attrof (D (f->decl)->attrs, "cold") != 0)
                       | (attrof (D (f->decl)->attrs, "export") != 0) << 1);

    each (t, f->params)
    {
        /* The layout of a type can change without its name.  */
        keynum (k, T (t)->hash);
        keynum (k, layout (t)->size);
        keynum (k, layout (t)->align);

        if (T (t)->kind == t_ref && !isfat (t))
        {
            keynum (k, layout (T (t)->of)->size);
            keynum (k, layout (T (t)->of)->align);
        }
    }

    keynum (k, layout (f->result)->size);
}

/* Add the layout of T to K, as the code uses it.  */
static void
keylayout (lemkey_t *k, type_t t)
{
    const typeinfo_t *x = layout (t);

    keynum (k, x->hash);
    keynum (k, x->size);
    keynum (k, x->align);

    each (p, x->places) keynum (k, p);

    each (p, x->numbers) keynum (k, p);
}

/* Set the key of function I to a hash of all that LLVM sees of it.  */
static void
keyof_ (inst_t i)
{
    instinfo_t *f = F (i);
    mir_t *m = f->mir;
    lemkey_t *k = &f->key;
    struct keying x = { k, m };

    keyhead (k, i);

    for (uint32_t l = 0; l < m->locals.n; l++)
    {
        keylayout (k, m->locals.at[l].type);
        keynum (k, m->locals.at[l].isvalue);
    }

    for (uint32_t n = 0; n < m->order.n; n++)
    {
        const block_t *b = m->blocks.at + m->order.at[n];

        keynum (k, m->order.at[n]);

        for (uint32_t j = 0; j < b->stmts.n; j++)
        {
            stmt_t *s = b->stmts.at + j;

            keynum (k, s->kind | s->op << 8 | s->check << 16 | s->why << 24);

            /* The place in the source only is in the text of a check.  */
            if (s->check == x_checked && s->pos)
            {
                uint32_t line, column;
                const file_t *file = fileat (s->pos, &line, &column);

                keyadd (k, file->path, strlen (file->path));
                keynum (k, line);
                keynum (k, column);
            }

            if (s->dst)
            {
                keyplace (&x, s->dst);
                keylayout (k, m->places.at[s->dst].type);
            }

            if (s->place)
            {
                keyplace (&x, s->place);
                keylayout (k, m->places.at[s->place].type);
            }

            if (s->fn)
                keyhead (k, s->fn);

            eachopnd (m, s, keyopnd, &x);

            if (s->list)
                keynum (k, m->lists.at[s->list]);

            if (s->kind == s_phi)
                for (uint32_t p = 1; p < m->lists.at[s->list]; p += 2)
                    keynum (k, m->lists.at[s->list + p]);
        }

        keynum (k, b->end);
        keynum (k, b->to[0]);
        keynum (k, b->to[1]);
        keyopnd (m, (opnd_t *)&b->cond, &x);
    }

    /* The types that places go through matter as well.  */
    for (uint32_t p = 1; p < m->places.n; p++)
        if (m->places.at[p].n)
            keylayout (k, m->places.at[p].type);
}

/* Units.  */

struct job
{
    unit_t u;
    lemkey_t key;
    nums_t own, seen;
    char *path;
    bool isdone;
};

static struct
{
    vec (struct job) jobs;
    emit_t emit;
    link_t link;
    uint32_t next;
} w;

/* Load the library that knows LLVM.  */
static void
startllvm (void)
{
    if (w.emit)
        return;

    void *library = dlopen (ownfile ("liblemgen.so"), RTLD_NOW | RTLD_LOCAL);

    if (!library)
        die ("cannot load LLVM: %s", dlerror ());

    w.emit = (emit_t)dlsym (library, "lem_emit");
    w.link = (link_t)dlsym (library, "lem_link");

    if (!w.emit || !w.link)
        die ("liblemgen.so is damaged");
}

/* Make object files until there are no more to make.  */
static void *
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

/* Divide the functions in ALL into units.  */
static void
divide (const nums_t *all)
{
    map_t counts = { 0 }, units = { 0 };
    uint32_t many = options.isrelease ? manyfunctions : fewfunctions;

    for (uint32_t i = 0; i < all->n; i++)
        ++*mapat (&counts, homeof (all->at[i]) + 1);

    for (uint32_t i = 0; i < all->n; i++)
    {
        inst_t f = all->at[i];
        uint32_t home = homeof (f), n = mapget (&counts, home + 1), parts = 1;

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
static void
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

/* Return the first file that PATTERN fits, or fail.  */
static const char *
findfile (const char *const *patterns, const char *what)
{
    for (; *patterns; patterns++)
    {
        glob_t g;
        const char *path = NULL;

        if (!glob (*patterns, 0, NULL, &g) && g.gl_pathc)
            path = print ("%s", g.gl_pathv[g.gl_pathc - 1]);

        globfree (&g);

        if (path)
            return path;
    }

    die ("cannot find %s, which programs need", what);
}

/* Link all object files as OUTPUT.  */
static bool
linkall (const char *output, const nums_t *libraries)
{
    static const char *const starts[]
        = { "/usr/lib/Scrt1.o", "/usr/lib64/Scrt1.o", "/usr/lib/*/Scrt1.o",
            NULL };
    static const char *const gccs[]
        = { "/usr/lib/gcc/*linux*/*/libgcc.a",
            "/usr/lib64/gcc/*linux*/*/libgcc.a", NULL };
    static const char *const loaders[]
        = { "/lib64/ld-linux-x86-64.so.2", "/lib/ld-linux-aarch64.so.1", NULL };
    const char *start = findfile (starts, "Scrt1.o of the library for C");
    const char *folder
        = print ("%.*s", (int)(strrchr (start, '/') - start), start);
    vec (const char *) args = { 0 };
    char *new = print ("%s.new", output);

    push (&args, "ld.lld");
    push (&args, "-pie");
    push (&args, "--as-needed");
    push (&args, "-dynamic-linker");
    push (&args, findfile (loaders, "the loader of programs"));
    push (&args, "-o");
    push (&args, new);

    if (options.isrelease)
        push (&args, "-s");

    push (&args, start);
    push (&args, print ("%s/crti.o", folder));

    for (uint32_t i = 0; i < w.jobs.n; i++)
        push (&args, w.jobs.at[i].path);

    push (&args, print ("-L%s", folder));

    for (uint32_t i = 0; i < libraries->n; i++)
        push (&args, print ("-l%s", textof (libraries->at[i])));

    push (&args, "-lm");
    push (&args, "-lc");
    push (&args, findfile (gccs, "libgcc.a"));
    push (&args, print ("%s/crtn.o", folder));

    bool good = w.link (args.at, args.n);

    free (args.at);

    /* A program that runs keeps its old file.  */
    if (good && rename (new, output))
        die ("cannot write %s: %s", output, strerror (errno));

    if (!good)
        unlink (new);

    return good;
}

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
