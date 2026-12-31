/* key.c - Hashes of what LLVM sees of a function.

   Part of the LEM project, under the MIT License.
   SPDX-License-Identifier: MIT.  */

#include "build/unit.h"

/* Keys.  */

struct keying
{
    lemkey_t *k;
    const mir_t *m;
};

/* Add what a caller of I sees to K.  */
void
keyhead (lemkey_t *k, inst_t i)
{
    const instinfo_t *f = F (i);

    keytext (k, f->name);
    keynum (k, T (f->result)->hash);
    keynum (k, f->effects | f->isextern << 8 | f->istaken << 9
                   | f->inlining << 10);

    if (f->decl)
    {
        list_t attrs = D (f->decl)->attrs;
        const char *section = attrtext (attrs, name_section);
        node_t own = attrof (attrs, name_target);

        keynum (k, (attrof (attrs, name_cold) != 0)
                       | (attrof (attrs, name_hot) != 0) << 1 | f->isnamed << 2
                       | f->isweak << 3);
        keytext (k, section ? section : "");

        if (own)
            each (x, N (own)->b)
                keytext (k, textof (N (x)->a));
    }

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

/* Add the table number I to K.  */
static void
keytable (lemkey_t *k, uint32_t i)
{
    keynum (k, T (tables.at[i].type)->hash);

    each (f, tables.at[i].all)
    {
        if (f)
            keyhead (k, f);
    }

    const typeinfo_t *t = layout (tables.at[i].type);

    keynum (k, t->size);
    keynum (k, t->align);

    if (tables.at[i].end)
        keyhead (k, tables.at[i].end);
}

/* Add the T at AT to K, with all that it leads to.  */
static void
keybytes (lemkey_t *k, type_t t, const char *at)
{
    addrs_t addrs = { 0 };
    uint64_t done = 0;

    findaddrs (t, at, 0, &addrs);

    for (uint32_t i = 0; i < addrs.n; i++)
    {
        const addr_t *l = addrs.at + i;

        /* An address is not the same in each run.  */
        keyadd (k, at + done, l->at - done);
        done = l->at + target.word;

        if (l->fn)
            keyhead (k, l->fn);
        else
        {
            keybytes (k, l->type, l->to);

            if (l->table)
            {
                keytable (k, l->table);
                done += target.word;
            }
        }
    }

    keyadd (k, at + done, layout (t)->size - done);
    vecdrop (&addrs);
}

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
        keynum (x->k, c->kind);
        keynum (x->k, T (c->type)->hash);

        switch (c->kind)
        {
        case c_text:
            keysym (x->k, c->a);
            break;

        case c_fn:
            keyhead (x->k, c->a);
            break;

        case c_asm:
        {
            const asm_t *a = asms.at + c->a;

            keysym (x->k, a->text);
            keynum (x->k, (uint64_t)a->in.n << 32 | a->out.n);
            keyadd (x->k, a->order.at, a->order.n * sizeof *a->order.at);
            keyadd (x->k, a->ties.at, a->ties.n * sizeof *a->ties.at);

            for (uint32_t i = 0; i < a->in.n; i++)
                keysym (x->k, a->in.at[i]);

            for (uint32_t i = 0; i < a->out.n; i++)
                keysym (x->k, a->out.at[i]);

            each (y, a->clobbers)
                keysym (x->k, y);
            break;
        }

        case c_table:
            keytable (x->k, c->a);
            break;

        case c_blob:
            keybytes (x->k, c->type, blobs.at[c->a].at);
            break;

        case c_at:
            keybytes (x->k, T (c->type)->of, blobs.at[c->a].at);
            break;

        case c_static:
        {
            list_t attrs = D (c->a)->attrs;

            keytext (x->k, declpath (c->a));
            keynum (x->k, blobs.at[valueof (c->a)].align);

            each (a, attrs)
            {
                const char *text = attrtext (attrs, N (a)->a);

                keysym (x->k, N (a)->a);

                if (text && N (itemof (N (a)->b, 0))->kind == n_text)
                    keytext (x->k, text);
            }

            if (!D (c->a)->isextern)
                keybytes (x->k, T (c->type)->of, blobs.at[valueof (c->a)].at);

            break;
        }

        default:
            keyadd (x->k, &c->bits, sizeof c->bits);
        }
    }
}

/* Add the layout of T to K, as the code uses it.  */
static void
keylayout (lemkey_t *k, type_t t)
{
    const typeinfo_t *x = layout (t);

    keynum (k, x->hash);
    keynum (k, x->size);
    keynum (k, x->align);

    each (p, x->places)
        keynum (k, p);

    each (p, x->numbers)
        keynum (k, p);

    keynum (k, x->tagat);

    if (x->niche)
    {
        const niche_t *s = niches.at + x->niche;

        keynum (k, T (s->as)->hash);
        keynum (k, s->big);
        keynum (k, s->first);
    }
}

/* Add the line at POS to K.  */
static void
keypos (lemkey_t *k, uint32_t pos)
{
    uint32_t line, column;

    if (!pos)
        return;

    const file_t *file = fileat (pos, &line, &column);

    keytext (k, file->path);
    keynum (k, line);
    keynum (k, column);
}

/* Add the names of the parts of T to K.  */
static void
keynames (lemkey_t *k, type_t t)
{
    const typeinfo_t *x = layout (t);

    while (x->kind == t_ref || x->kind == t_ptr || x->kind == t_array)
        t = x->of, x = T (t);

    if (x->kind != t_struct && x->kind != t_enum)
        return;

    keypos (k, posof (x->decl));

    each (f, layout (t)->fields)
        keytext (k, partname (t, -1, i_f));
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

        if (options.isdebug && m->locals.at[l].name)
        {
            keytext (k, textof (m->locals.at[l].name));
            keypos (k, m->locals.at[l].pos);
            keynames (k, m->locals.at[l].type);
        }
    }

    eachblock (number, m)
    {
        const block_t *b = m->blocks.at + number;

        keynum (k, number);

        eachstmt (s, b)
        {
            keynum (k, s->kind | s->op << 8 | s->check << 16
                           | (s->kind == s_atomic ? s->why << 24 : 0));

            /* The place in the source is not in the unit of a check, but that
               of anything is in what debuggers read.  */
            if (options.isdebug)
                keypos (k, s->pos);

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

        keynum (k, b->end | b->odds << 8 | b->hints.unroll << 16
                       | (uint64_t)b->hints.vector << 24);
        keynum (k, b->to[0]);
        keynum (k, b->to[1]);
        keyopnd (m, (opnd_t *)&b->cond, &x);
    }

    /* The types that places go through matter as well.  */
    for (uint32_t p = 1; p < m->places.n; p++)
        if (m->places.at[p].n)
            keylayout (k, m->places.at[p].type);
}
