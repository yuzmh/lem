/* place.c - Places that expressions name.

   Part of the LEM project, under the MIT License.
   SPDX-License-Identifier: MIT.  */

#include "gen/gen.h"
#include <stdlib.h>
#include <string.h>

/* Places.  */

/* Return PLACE behind all its references.  */
uint32_t
derefall (uint32_t place)
{
    while (T (baseof (placetype (place)))->kind == t_ref)
        place = deref (place);

    return place;
}

/* Return the length of the array or the slice in PLACE.  */
val_t
lengthof (uint32_t place, uint32_t pos)
{
    const typeinfo_t *t = T (baseof (placetype (place)));

    if (t->kind == t_array)
        return number (ty_usize, t->value);

    /* A slice always is behind a reference or a pointer.  */
    place_t p = M->places.at[place];
    uint32_t ref = again (place);

    M->places.at[ref].n = p.n - 1;
    M->places.at[ref].type = typeref (p.type, false);

    return give ((stmt_t){ .kind = s_len, .a = opnd (v_copy, ref) }, ty_usize,
                 pos);
}

/* Return whether PLACE can change.  */
static bool
ismutable (uint32_t place)
{
    place_t p = M->places.at[place];
    bool ismut = M->locals.at[p.local].ismut || istemp (placeof (p.local));
    bool isonly = true;

    eachstep (x, M, place)
        if (x.step.kind == p_deref)
        {
            isonly = x.on->ismut && (isonly || x.on->kind == t_ptr);
            ismut = isonly;
        }

    return ismut;
}

/* Give all places without steps the types of their locals.  */
static void
retype (void)
{
    for (uint32_t i = 1; i < M->places.n; i++)
        if (!M->places.at[i].n)
            M->places.at[i].type = M->locals.at[M->places.at[i].local].type;
}

/* Make X, a part of a slice, one that can change.  */
static void
slicemut (const struct indexed *x, uint32_t pos)
{
    needsmut (x->object, pos);
    guard (x->object, true, pos);

    for (uint32_t i = x->first; i < x->last; i++)
    {
        stmt_t *s = M->blocks.at[x->block].stmts.at + i;
        local_t *l = M->locals.at + M->places.at[s->dst].local;

        if (s->kind == s_ref)
            s->op = 1;

        l->type = typeref (T (l->type)->of, true);
    }

    retype ();
}

/* Make PLACE, which a call of `index` led to, one of `indexmut`, as it has to
   change.  Nothing has used it yet.  */
static void
changeable (uint32_t place, uint32_t pos)
{
    for (uint32_t k = g->indexed.n; k-- > 0;)
    {
        struct indexed x = g->indexed.at[k];

        if (x.local != M->places.at[place].local)
            continue;

        g->indexed.at[k].local = 0;

        if (!x.fn)
        {
            slicemut (&x, pos);
            return;
        }

        type_t self = F (x.fn)->self;
        bool isderef = D (F (x.fn)->decl)->trait == roleof (r_deref);
        uint8_t role = isderef ? r_deref_mut : r_change;
        decl_t d = methodfor (self, role);

        if (!d)
            fail (pos, "this cannot change, because `%s` has no impl for %s",
                  typetext (self),
                  isderef ? "a change of `*x`" : "a change of `a[i]`");

        static const uint16_t bad[]
            = { name_pre, name_post, name_unsafe, name_target };

        for (int i = 0; i < 4; i++)
            if (attrof (D (d)->attrs, bad[i]))
                fail (pos, "`%s` cannot have `%s`", declpath (d),
                      textof (bad[i]));

        needspublic (d, pos);

        inst_t fn = instof (d, self, F (x.fn)->args);
        list_t a = F (fn)->params, b = F (x.fn)->params;

        if (countof (a) != countof (b) || itemof (a, 0) != typeref (self, true)
            || (countof (a) > 1 && itemof (a, 1) != itemof (b, 1))
            || F (fn)->result != typeref (T (F (x.fn)->result)->of, true))
            fail (pos, "`%s` has other types than `%s`", declpath (d),
                  declpath (F (x.fn)->decl));

        /* All that led to it can change, too.  */
        needsmut (x.object, pos);
        guard (x.object, true, pos);

        block_t *to = M->blocks.at + x.block;

        for (uint32_t i = x.first; i < to->stmts.n; i++)
        {
            stmt_t *s = to->stmts.at + i;

            if (s->kind == s_call && s->fn == x.fn)
            {
                opnd_t object = M->lists.at[s->list + 1];

                s->fn = fn;
                M->locals.at[M->places.at[s->dst].local].type = F (fn)->result;
                M->locals.at[M->places.at[indexof (object)].local].type
                    = itemof (a, 0);

                for (uint32_t j = x.first; j < i; j++)
                    if (to->stmts.at[j].kind == s_ref
                        && M->places.at[to->stmts.at[j].dst].local
                               == M->places.at[indexof (object)].local)
                        to->stmts.at[j].op = 1;
            }
        }

        M->locals.at[x.local].type = F (fn)->result;
        retype ();
        return;
    }
}

/* Call D, `index` or `deref` of the T in PLACE, with ARGS, and return the place
   that it gives.  */
static uint32_t
behind (decl_t d, type_t t, uint32_t place, list_t args, uint32_t pos)
{
    uint32_t block = g->cur, first = M->blocks.at[block].stmts.n;
    val_t v = call (d, t, 0, place, args, 0, pos);

    if (T (v.t)->kind != t_ref)
        fail (pos, "`%s` returns a reference", declpath (d));

    stmt_t *s = NULL;

    for (uint32_t i = first; i < M->blocks.at[block].stmts.n; i++)
        if (M->blocks.at[block].stmts.at[i].kind == s_call)
            s = M->blocks.at[block].stmts.at + i;

    inst_t fn = s ? s->fn : 0;
    uint32_t l = keep (v, pos);

    push (&g->indexed, (struct indexed){ l, block, first, place, fn, 0 });

    return deref (placeof (l));
}

uint32_t
through (uint32_t place, uint32_t pos)
{
    type_t t = baseof (placetype (place));
    decl_t d = t && T (t)->kind != t_ref ? methodfor (t, r_deref) : 0;

    return d ? behind (d, t, place, 0, pos) : 0;
}

/* Return the place that the function `index` of the T in PLACE gives for N.  */
static uint32_t
indexed (uint32_t place, type_t t, node_t n, uint32_t pos)
{
    decl_t d = methodfor (t, r_index);

    if (!d)
        fail (pos, "`%s` has no elements", typetext (placetype (place)));

    /* Its index may need other blocks, so it comes first.  */
    node_t params = N (D (d)->node)->c;

    if (countof (params) != 2)
        fail (pos, "`index` has `self` and one parameter");

    if (N (n)->kind != n_int && N (n)->kind != n_name)
    {
        type_t want
            = countof (D (d)->generics) > D (d)->nimpl
                  ? 0
                  : itemof (F (instof (d, t, T (baseof (t))->args))->params, 1);
        val_t v = want ? exprto (n, want) : expr (n, 0);
        sym_t name = symof ("index of");
        uint32_t l = keep (v, pos);

        bindname (name, 0, l);
        n = addnode (n_name, 0, pos, name, 0, 0, 0);
    }

    return behind (d, t, place, listof (&n, 1), pos);
}

/* Fail unless PLACE can change.  */
void
needsmut (uint32_t place, uint32_t pos)
{
    if (g->indexed.n && !ismutable (place))
        changeable (place, pos);

    bool isgood = ismutable (place);
    const place_t *p = M->places.at + place;

    if (isgood)
    {
        for (uint32_t i = 0; i < g->watched.n; i++)
            if (M->places.at[g->watched.at[i]].local == p->local
                && overlap (M, g->watched.at[i], place))
                fail (pos, "the condition of an arm cannot change what `match` "
                           "looks at");

        return;
    }

    sym_t name = M->locals.at[p->local].name;

    /* The address of a static is a constant that was just stored.  */
    eachstmt (s, M->blocks.at + g->cur)
        if (!name && s->kind == s_use && s->dst
            && M->places.at[s->dst].local == p->local
            && kindof (s->a) == v_const
            && M->constants.at[indexof (s->a)].kind == c_static)
            name = D (M->constants.at[indexof (s->a)].a)->name;

    fail (pos, "this cannot change, because `%s` is not %s",
          name ? textof (name) : "it", p->n ? "mutable" : "`mut`");
}

/* Return the element of PLACE at the index N.  */
static uint32_t
element (uint32_t place, node_t n, uint32_t pos)
{
    place = derefall (place);

    const typeinfo_t *t = T (baseof (placetype (place)));

    if (t->kind != t_array && t->kind != t_slice)
    {
        type_t self = baseof (placetype (place));
        uint32_t inner = methodfor (self, r_index) ? 0 : through (place, pos);

        return inner ? element (inner, n, pos) : indexed (place, self, n, pos);
    }

    type_t of = t->of;

    if (N (n)->kind == n_range)
    {
        /* A part of it, which is another slice.  */
        if (N (n)->op)
            fail (N (n)->pos, "a slice ends before its last index; use `..`");

        node_t from = N (n)->a, to = N (n)->b;
        val_t low
            = from ? hold (exprto (from, ty_usize), pos) : number (ty_usize, 0);
        val_t high = to ? hold (exprto (to, ty_usize), pos) : (val_t){ 0, 0 };
        val_t len = lengthof (place, pos);

        high = to ? high : len;

        if (from)
            ensurethat (operate (o_le, low, high, ty_bool, pos), y_bound, 0,
                        pos);

        if (to)
            ensurethat (operate (o_le, high, len, ty_bool, pos), y_bound, 0,
                        pos);

        /* It is one to read, until something needs it to change.  */
        uint32_t block = g->cur, first = M->blocks.at[block].stmts.n;
        val_t all = coerce (refto (place, false, pos),
                            typeref (typeslice (of), false), pos);
        stmt_t s = { .kind = s_offset,
                     .a = all.o,
                     .b = low.o,
                     .list = operands (&high, 1) };
        val_t part = give (s, all.t, pos);
        uint32_t l = M->places.at[indexof (part.o)].local;

        push (&g->indexed, (struct indexed){ l, block, first, place, 0,
                                             M->blocks.at[block].stmts.n });

        return deref (placeof (l));
    }

    val_t i = exprto (n, ty_usize);
    uint32_t l = keep (hold (i, pos), pos);
    val_t len = lengthof (place, pos);
    uint32_t at = placeof (l);

    add ((stmt_t){ .kind = s_bound,
                   .a = opnd (v_copy, at),
                   .b = len.o,
                   .why = y_bound,
                   .check = g->mode == 2 ? x_never : x_open },
         pos);

    return stepto (place, p_index, l, of);
}

/* Return the field NAME of PLACE.  */
static uint32_t
fieldof (uint32_t place, sym_t name, uint32_t pos)
{
    place = derefall (place);

    type_t t = baseof (placetype (place));
    const typeinfo_t *x = T (t);
    int i = -1;

    if (x->kind == t_struct)
    {
        i = memberof (x->decl, name);

        if (i >= 0)
        {
            node_t m = itemof (N (D (x->decl)->node)->c, i);

            if (!N (m)->op && !g->mode && !sees (g->env.mod, D (x->decl)->mod))
                fail (pos, "the field `%s` of `%s` is private", textof (name),
                      typetext (t));

            return stepto (place, p_field, i, itemof (layout (t)->fields, i));
        }
    }
    else if (x->kind == t_tuple)
    {
        i = strspn (textof (name), "0123456789") == lenof (name)
                ? atoi (textof (name))
                : -1;

        if (i >= 0 && i < (int)countof (x->args))
            return stepto (place, p_field, i, itemof (x->args, i));
    }

    uint32_t inner = through (place, pos);

    if (inner)
        return fieldof (inner, name, pos);

    fail (pos, "`%s` has no field `%s`", typetext (t), textof (name));
}

void
needspublic (decl_t d, uint32_t pos)
{
    if (!D (d)->ispub && !sees (g->env.mod, D (d)->mod))
        fail (pos, "`%s` is private", declpath (d));
}

void
needsunsafe (decl_t d, const char *doing, uint32_t pos)
{
    node_t cap = attrof (D (d)->attrs, name_unsafe);
    uint32_t caps
        = (cap ? featset (cap) : 0) | (D (d)->isextern ? bit (i_ffi) : 0);
    node_t uses = attrof (D (d)->attrs, name_target);
    node_t has = attrof (D (F (g->inst)->decl)->attrs, name_target);
    const char *x, *y;

    /* The processor that runs this may not know its instructions, unless this
       function has them as well.  Who has its address can be any other.  */
    for (uint32_t i = 0; (x = attrarg (uses, i)); i++)
    {
        bool isknown = false;

        for (uint32_t k = 0; *doing == 'c' && (y = attrarg (has, k)); k++)
            isknown |= !strcmp (x, y);

        caps |= isknown ? 0 : bit (i_asm);
    }

    if (caps)
        needscap (caps, print ("%s `%s`", doing, textof (D (d)->name)), pos);
}

/* Allow the unsafe capabilities SET here, if the attributes grant them.  */
void
needscap (uint32_t set, const char *what, uint32_t pos)
{
    uint32_t left = set & ~g->granted;

    if (left)
        fail (pos, "%s needs `#[unsafe(%s)]`", what,
              featnames[__builtin_ctz (left)]);
}

uint32_t
place (node_t n)
{
    const tree_t *x = N (n);

    switch (x->kind)
    {
    case n_name:
    {
        uint32_t l = findname (n);

        if (l)
            return namedby (l);

        sym_t rest;
        decl_t d = pathof (n, &g->env, &rest, NULL);

        if (d && !rest && D (d)->kind == n_static)
            return staticplace (d, x->pos);

        break;
    }

    case n_field:
        return fieldof (place (x->a), x->b, x->pos);

    case n_index:
        return element (place (x->a), x->b, x->pos);

    case n_with:
    {
        uint32_t p = 0;
        val_t v = with (n, 0, &p);

        return p ? p : placeof (keep (v, x->pos));
    }

    case n_deref:
    {
        uint32_t p = place (x->a);
        uint8_t kind = T (baseof (placetype (p)))->kind;

        if (kind == t_ptr)
            needscap (bit (i_mem), "reading through a pointer", x->pos);
        else if (kind != t_ref)
        {
            uint32_t inner = through (p, x->pos);

            if (!inner)
                fail (x->pos, "`%s` is not a reference",
                      typetext (placetype (p)));

            return inner;
        }

        return deref (p);
    }
    }

    return placeof (keep (expr (n, 0), x->pos));
}
