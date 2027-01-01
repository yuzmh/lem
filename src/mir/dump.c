/* dump.c - Prints MIR.

   Part of the Melo project, under the MIT License.
   SPDX-License-Identifier: MIT.  */

#include "melo.h"
#include <stdio.h>

/* Text.  */

/* Return the text of the local L.  */
static const char *
localtext (const mir_t *m, uint32_t l)
{
    sym_t name = m->locals.at[l].name;

    return name ? print ("%s.%u", textof (name), l) : print ("_%u", l);
}

/* Return the text of PLACE.  */
static const char *
placetext (const mir_t *m, uint32_t place)
{
    const place_t *p = m->places.at + place;
    const char *text = localtext (m, p->local);

    for (uint32_t i = 0; i < p->n; i++)
    {
        proj_t x = m->projs.at[p->first + i];

        text = x.kind == p_deref   ? print ("(*%s)", text)
               : x.kind == p_field ? print ("%s.%u", text, x.a)
               : x.kind == p_index ? print ("%s[%s]", text, localtext (m, x.a))
                                   : print ("%s as %u", text, x.a);
    }

    return text;
}

/* Return the text of O.  */
static const char *
opndtext (const mir_t *m, opnd_t o)
{
    if (!o)
        return "-";

    if (kindof (o) != v_const)
        return print ("%s%s", kindof (o) == v_move ? "move " : "",
                      placetext (m, indexof (o)));

    const constant_t *c = m->constants.at + indexof (o);

    if (c->kind != c_bits)
        return print ("constant %u", c->a);

    return print ("%" PRId64 "%s", (int64_t)c->bits, typetext (c->type));
}

void
dump (inst_t i)
{
    static const char *const kinds[]
        = { "none",  "use",     "bin",  "un",   "cast", "ref",    "addr",
            "len",   "make",    "fill", "tag",  "call", "offset", "check",
            "bound", "assume",  "drop", "dead", "tree", "quote",  "atomic",
            "asm",   "compare", "copy", "math", "does", "lanes",  "phi" };
#define onenative(name, attrs, text) #name,
    static const char *const native[] = { "", natives (onenative) };
#undef onenative

    mir_t *m = F (i)->mir;

    printf ("fn %s -> %s\n", F (i)->name, typetext (F (i)->result));

    eachblock (number, m)
    {
        const block_t *b = m->blocks.at + number;

        printf ("  %u:\n", number);

        eachstmt (s, b)
        {
            printf ("    ");

            if (s->dst)
                printf ("%s: %s = ", placetext (m, s->dst),
                        typetext (m->places.at[s->dst].type));

            printf ("%s", kinds[s->kind]);

            if (s->kind == s_bin || s->kind == s_un)
                printf (" `%s`", signs[s->op]);

            if (s->kind == s_math || s->kind == s_does || s->kind == s_lanes)
                printf (" %s", native[s->op]);

            if (s->kind == s_call)
                printf (" %s", s->fn   ? F (s->fn)->name
                               : s->op ? "object"
                                       : "value");
            else if (s->place)
                printf (" %s%s", s->op ? "mut " : "", placetext (m, s->place));

            if (s->a)
                printf (" %s", opndtext (m, s->a));

            if (s->b)
                printf (", %s", opndtext (m, s->b));

            for (uint32_t x = 1; s->list && x <= m->lists.at[s->list]; x++)
                if (s->kind == s_quote || (s->kind == s_phi && x % 2))
                    printf (" %u", m->lists.at[s->list + x]);
                else
                    printf (" (%s)", opndtext (m, m->lists.at[s->list + x]));

            printf ("%s\n", s->check == x_checked ? "  [checked]"
                            : s->check == x_open || s->check == x_far
                                ? "  [open]"
                                : "");
        }

        if (b->end == e_if)
            printf ("    if %s goto %u else %u\n", opndtext (m, b->cond),
                    b->to[0], b->to[1]);
        else if (b->end == e_goto)
            printf ("    goto %u\n", b->to[0]);
        else if (b->end == e_return && b->cond)
            printf ("    return %s\n", opndtext (m, b->cond));
        else
            printf ("    %s\n", b->end == e_return ? "return" : "stop");
    }
}
