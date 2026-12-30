/* quote.c - Runs macros, and what they do with trees.

   Part of the LEM project, under the MIT License.
   SPDX-License-Identifier: MIT.  */

#include "mir/run.h"

/* The values for the names of a quotation.  */
struct inserted
{
    const uint32_t *list;
    const struct frame *f;
};

static node_t
insert (node_t name, void *data)
{
    const struct inserted *x = data;

    for (uint32_t i = 2; i < x->list[0]; i += 2)
        if (x->list[i] == name)
            return integer (x->f, x->list[i + 1]);

    return 0;
}

void
quoteof (const struct frame *f, const stmt_t *s, void *to)
{
    const uint32_t *list = f->m->lists.at + s->list;
    struct inserted x = { list, f };
    node_t n = copytree (list[1], running.mark, insert, &x);

    memcpy (to, &n, sizeof n);
}

/* The parts of the tree N that a macro can ask for: its fields or variants, or
   the values of a variant.  */
static list_t
fieldsof (node_t n)
{
    switch (N (n)->kind)
    {
    case n_struct:
    case n_enum:
    case n_fn:
        return N (n)->c;
    case n_variant:
        return N (n)->b;
    case n_items:
    case n_block:
        return partsoftree (n);
    }

    return 0;
}

void
treeof (const struct frame *f, const stmt_t *s, void *to)
{
    struct
    {
        const char *at;
        uint64_t n;
    } text = { 0 };

    node_t n = 0;
    bool istext = s->op == tr_ident || s->op == tr_text || s->op == tr_error;

    if (istext)
    {
        text.at = (const char *)(uintptr_t)word (f, s->a, 0);
        text.n = word (f, s->a, 1);
    }
    else if (s->op != tr_number)
        n = integer (f, s->a);

    if (istext || s->op == tr_number || s->op == tr_add)
        ;
    else if (!n && s->op != tr_istext)
        fail (running.pos, "there is no tree here");
    else if (s->op == tr_istext || s->op == tr_said)
        ;
    else if (!n
             || (N (n)->kind < n_attr && N (n)->kind != n_items
                 && N (n)->kind != n_block))
        fail (running.pos, "this tree is no item, and no part of one");

    const tree_t *x = n ? N (n) : NULL;
    node_t made = 0;

    switch (s->op)
    {
    case tr_error:
        fail (expansions.at[running.mark].pos, "%.*s", (int)text.n, text.at);

    case tr_istext:
        *(bool *)to = x && x->kind == n_text;
        return;

    case tr_said:
        if (x->kind != n_text)
            fail (running.pos, "this tree is no text");

        writeaddress (to, textof (x->a));
        writeword ((char *)to + target.word, lenof (x->a));
        return;

    case tr_text:
        if (s->b)
        {
            /* Two texts become one.  */
            uint64_t more = word (f, s->b, 1);
            char *all = take (text.n + more + 1);

            memcpy (all, text.at, text.n);
            memcpy (all + text.n, (const char *)(uintptr_t)word (f, s->b, 0),
                    more);
            text.at = all;
            text.n += more;
        }

        made = addnode (n_text, 0, running.pos, intern (text.at, text.n), 0, 0,
                        0);
        break;

    case tr_ident:
        if (s->b)
        {
            text.at = print ("%.*s%lu", (int)text.n, text.at,
                             (unsigned long)integer (f, s->b));
            text.n = strlen (text.at);
        }

        if (!text.n)
            fail (running.pos, "a name has at least one letter");

        for (uint64_t i = 0; i < text.n; i++)
            if (text.at[i] != '_' && !(text.at[i] >= '0' && text.at[i] <= '9')
                && !((text.at[i] | 32) >= 'a' && (text.at[i] | 32) <= 'z'))
                fail (running.pos, "`%.*s` is not a name", (int)text.n,
                      text.at);

        /* It means what it does where the macro is called.  */
        made = addnode (n_name, 0, running.pos, intern (text.at, text.n), 0, 0,
                        expansions.at[running.mark].mark);
        break;

    case tr_number:
        ints.at[ints.n] = integer (f, s->a);
        made = addnode (n_int, 0, running.pos, ints.n++, 0, 0, 0);
        break;

    case tr_add:
    {
        nums_t all = { 0 };
        node_t both[] = { n, integer (f, s->b) };

        for (int i = 0; i < 2; i++)
            each (y, partsoftree (both[i]))
                push (&all, y);

        made = addnode (n_items, 0, x->pos, listof (all.at, all.n), 0, 0, 0);
        vecdrop (&all);
        break;
    }

    case tr_name:
        if (x->kind < n_attr || x->kind == n_impl || x->kind == n_extern)
            fail (running.pos, "this item has no name");

        writeaddress (to, textof (x->a));
        writeword ((char *)to + target.word, lenof (x->a));
        return;

    case tr_isenum:
        *(bool *)to = x->kind == n_enum;
        return;

    case tr_count:
        writeword (to, countof (fieldsof (n)));
        return;

    case tr_field:
    {
        uint64_t i = integer (f, s->b);
        list_t l = fieldsof (n);

        if (i >= countof (l))
            fail (running.pos, "there is no field %lu", (unsigned long)i);

        made = itemof (l, i);
        break;
    }

    case tr_type:
        if (x->kind == n_member || x->kind == n_param)
            made = x->b;
        else if (x->kind == n_struct || x->kind == n_enum)
        {
            /* The item with the names that it has in <>.  */
            nums_t all = { 0 };

            each (g, x->b)
                push (&all, addnode (n_name, 0, x->pos, N (g)->a, 0, 0, 0));

            made = addnode (n_name, 0, x->pos, x->a, listof (all.at, all.n), 0,
                            expansions.at[running.mark].mark);
            vecdrop (&all);
        }
        else
            fail (running.pos, "this has no type");
        break;
    }

    memcpy (to, &made, sizeof made);
}

__typeof__ (expansions) expansions;

node_t
expand (inst_t i, list_t args, uint32_t pos, uint32_t mark, bool isitem)
{
    const instinfo_t *f = F (i);
    const tree_t *x = N (D (f->decl)->node);
    uint32_t n = countof (x->c), count = countof (args);
    void *at[n + 1];
    node_t *trees = take ((count + 1) * sizeof *trees), result = 0;
    char rest[16];

    if (f->result != ty_tree)
        fail (x->pos, "a macro returns an Expr or Items");

    each (a, args)
        trees[i_a] = a;

    each (p, x->c)
    {
        type_t t = itemof (f->params, i_p);

        /* The last one can take all that are left.  */
        if (t != ty_tree && T (t)->kind == t_ref)
        {
            writeaddress (rest, trees + i_p);
            writeword (rest + target.word, count - i_p);
            at[i_p] = rest;
        }
        else if (t != ty_tree)
            fail (N (p)->pos, "a macro has parameters of the types Expr, Type "
                              "and Item, and [Expr] at the end");
        else
            at[i_p] = trees + i_p;
    }

    if (expansions.n > 1000000)
        fail (pos, "there are too many calls of macros");

    uint32_t before = running.mark;

    expansions.at[expansions.n]
        = (struct expansion){ f->decl, pos, mark, before, 0, isitem };
    running.mark = expansions.n++;

    trap_t t;

    if (!trapped (&t))
    {
        untrap (&t);
        running.mark = before;
        leave ();
    }

    evaluate (i, at, &result, pos);
    untrap (&t);
    running.mark = before;

    if (!result)
        fail (pos, "this macro returns nothing");

    return result;
}
