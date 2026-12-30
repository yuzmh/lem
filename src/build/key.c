/* key.c - Hashes of what LLVM sees of a function.

   Part of the LEM project, under the MIT License.
   SPDX-License-Identifier: MIT.  */

#include "build/unit.h"
#include <string.h>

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

        if (c->kind == c_static)
        {
            const char *name = declpath (c->a);

            keyadd (x->k, name, strlen (name));
        }
    }
}

/* Add what a caller of I sees to K.  */
void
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
void
keyof_ (inst_t i)
{
    instinfo_t *f = F (i);
    mir_t *m = f->mir;
    lemkey_t *k = &f->key;
    struct keying x = { k, m };

    keyhead (k, i);
    keynum (k, f->isshared);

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

            keynum (k, s->kind | s->op << 8 | s->check << 16);

            /* The place in the source is not in the unit of a check, but that
               of anything is in what debuggers read.  */
            if (options.isdebug && s->pos)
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
