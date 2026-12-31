/* pat.c - Reads types and patterns.

   Part of the Melo project, under the MIT License.
   SPDX-License-Identifier: MIT.  */

#include "front/parse.h"
#include <string.h>

/* Types.  */

node_t
readtype (void)
{
    uint32_t pos = p.now.pos;
    node_t n = 0;

    deeper ();

    switch (p.now.kind)
    {
    case k_both:
    case k_and:
        n = readref (readtype);
        break;

    case k_mul:
    {
        nexttoken ();

        bool ismut = accept (k_mut);

        if (!ismut)
            expect (k_const, "`const` or `mut`");

        n = addnode (n_ptr, ismut, pos, readtype (), 0, 0, 0);
        break;
    }

    case k_left:
        nexttoken ();
        n = readtype ();

        if (accept (k_semi))
            n = addnode (n_repeat, 0, pos, n, readexpr (), 0, 0);
        else
            n = addnode (n_slice, 0, pos, n, 0, 0, 0);

        expect (k_right, "`]`");
        break;

    case k_open:
    {
        uint32_t start = p.stack.n;

        nexttoken ();

        bool iscomma = readseq (readtype, k_close, "`)`");

        if (p.stack.n == start + 1 && !iscomma)
            n = p.stack.at[--p.stack.n];
        else
            n = addnode (n_tuple, 0, pos, since (start), 0, 0, 0);

        break;
    }

    case k_fn:
    {
        uint32_t start = p.stack.n;

        nexttoken ();
        expect (k_open, "`(`");
        readseq (readtype, k_close, "`)`");
        n = accept (k_arrow) ? readtype ()
                             : addnode (n_tuple, 0, pos, 0, 0, 0, 0);
        push (&p.stack, n);
        n = addnode (n_sign, 0, pos, since (start), 0, 0, 0);
        break;
    }

    case k_impl:
    {
        nexttoken ();

        list_t bounds = readbounds (0);

        n = addnode (n_some, 0, pos, bounds, 0, 0, 0);

        /* `x: impl Trait` is `x: T` with a `T: Trait` that nobody can name.  */
        if (p.some)
        {
            sym_t s = symof (print ("impl %u", p.some->n));

            push (p.some, addnode (n_generic, 0, pos, s, bounds, 0, 0));
            n = addnode (n_name, 0, pos, s, 0, 0, 0);
        }

        break;
    }

    case k_dollar:
    case k_name:
        if (isobject ())
        {
            nexttoken ();

            bool ismut = accept (k_mut);

            if (ismut && p.now.kind != k_fn)
                missing ("`fn`");

            n = p.now.kind == k_fn ? readtype () : readpath (true);
            n = addnode (n_dyn, ismut, pos, n, 0, 0, 0);
            break;
        }

        n = readpath (true);
        break;

    default:
        missing ("a type");
    }

    p.depth--;

    return n;
}

/* Patterns.  */

list_t
inits (bool ispattern, bool *open)
{
    uint32_t start = p.stack.n;

    while (p.now.kind != k_finish)
    {
        onlywhen (readattrs (false));

        bool isoff = p.isoff;
        uint32_t pos = p.now.pos;

        if (p.now.kind == k_to)
        {
            nexttoken ();

            /* What the pattern leaves out, or where the rest is from.  */
            if (ispattern)
                *open = true;
            else
                push (&p.stack, addnode (n_init, 0, pos, 0, readexpr (), 0, 0));

            accept (k_comma);
            break;
        }

        bool ismut = ispattern && accept (k_mut);
        sym_t s = p.now.value;
        node_t x;

        /* A tuple has numbers.  */
        if (p.now.kind == k_int && p.next.kind == k_colon)
        {
            s = symof (print ("%u", (unsigned)ints.at[s]));
            nexttoken ();
        }
        else
            s = readname ("the name of a field");

        /* Fields that a macro made.  */
        if (isspliced (s) && p.now.kind != k_colon)
        {
            if (!isoff)
                push (&p.stack,
                      addnode (n_splice, 0, pos, s & ~(1u << 31), 0, 0, 0));

            if (!accept (k_comma))
                break;

            continue;
        }

        if (!ismut && accept (k_colon))
            x = ispattern ? readpattern () : readexpr ();
        else
            x = addnode (ispattern ? n_bind : n_name, ismut, pos, s, 0, 0, 0);

        x = addnode (n_init, 0, pos, s, x, 0, 0);

        if (!isoff)
            push (&p.stack, x);

        if (!accept (k_comma))
            break;
    }

    expect (k_finish, "`}`");

    return since (start);
}

node_t
readliteral (void)
{
    tok_t t = p.now;

    nexttoken ();

    switch (t.kind)
    {
    case k_int:
        return addnode (n_int, 0, t.pos, t.value, t.suffix, 0, 0);
    case k_float:
        return addnode (n_float, 0, t.pos, t.value, t.suffix, 0, 0);
    case k_text:
        return addnode (n_text, 0, t.pos, t.value, 0, 0, 0);
    case k_true:
    case k_false:
        return addnode (n_bool, 0, t.pos, t.kind == k_true, 0, 0, 0);
    case k_sub:
        if (p.now.kind == k_int || p.now.kind == k_float)
            return addnode (n_un, o_neg, t.pos, readliteral (), 0, 0, 0);
    }

    fail (t.pos, "expected a value before %s", tokentext (t));
}

/* Return whether a number can begin here.  */
static bool
isnumber (void)
{
    return p.now.kind == k_int || p.now.kind == k_float || p.now.kind == k_sub;
}

/* Return a part of a list: a pattern, or `..` for as many as there are.  */
static node_t
listpattern (void)
{
    uint32_t pos = p.now.pos;

    if (p.now.kind != k_to || p.next.kind == k_int || p.next.kind == k_sub)
        return readpattern ();

    nexttoken ();

    return addnode (n_any, 1, pos, 0, 0, 0, 0);
}

/* Return the name S, and the pattern behind its `@` if there is one.  */
static node_t
binding (sym_t s, bool ismut, uint32_t pos)
{
    node_t inner = 0;

    if (accept (k_at))
        inner = p.now.kind == k_to ? listpattern () : onepattern ();

    return addnode (n_bind, ismut, pos, s, inner, 0, 0);
}

/* Return a pattern without `|`.  */
node_t
onepattern (void)
{
    uint32_t pos = p.now.pos, start = p.stack.n;

    switch (p.now.kind)
    {
    case k_mut:
        nexttoken ();
        return binding (readname ("a name"), true, pos);

    case k_dollar:
    case k_name:
    {
        if (isword (name__))
        {
            nexttoken ();
            return addnode (n_any, 0, pos, 0, 0, 0, 0);
        }

        node_t n = readpath (false);

        if (accept (k_open))
        {
            readseq (readpattern, k_close, "`)`");

            return addnode (n_part, 0, pos, n, since (start), 0, 0);
        }

        if (p.now.kind == k_begin)
        {
            bool open = false;

            nexttoken ();

            list_t l = inits (true, &open);

            return addnode (n_fields, open, pos, n, l, 0, 0);
        }

        if (N (n)->kind == n_splice)
            return binding (splicedname (N (n)->a), false, pos);

        /* A name alone may be a constant or a variant, too, which only its
           declaration tells.  */
        if (!N (n)->c && !N (n)->b)
            return binding (N (n)->a, false, pos);

        return addnode (n_part, 0, pos, n, 0, 0, 0);
    }

    case k_open:
        nexttoken ();

        /* One pattern without a comma only stands in parentheses.  */
        if (!readseq (readpattern, k_close, "`)`") && p.stack.n == start + 1)
            return p.stack.at[--p.stack.n];

        return addnode (n_tuple, 0, pos, since (start), 0, 0, 0);

    case k_left:
        nexttoken ();
        readseq (listpattern, k_right, "`]`");

        return addnode (n_array, 0, pos, since (start), 0, 0, 0);

    default:
    {
        bool isbelow = p.now.kind == k_to || p.now.kind == k_upto;
        node_t n = isbelow ? 0 : readliteral ();

        if (p.now.kind == k_to || p.now.kind == k_upto)
        {
            bool isupto = p.now.kind == k_upto;

            nexttoken ();

            node_t to = isbelow || isupto || isnumber () ? readliteral () : 0;

            n = addnode (n_range, isupto, pos, n, to, 0, 0);
        }

        return n;
    }
    }
}

node_t
readpattern (void)
{
    uint32_t pos = p.now.pos, start = p.stack.n;

    deeper ();

    node_t n = onepattern ();

    if (p.now.kind == k_or)
    {
        push (&p.stack, n);

        while (accept (k_or))
        {
            n = onepattern ();
            push (&p.stack, n);
        }

        n = addnode (n_alt, 0, pos, since (start), 0, 0, 0);
    }

    p.depth--;

    return n;
}

/* Add the names that N declares to those in DATA, or report the ones that are
   there. This never ends a walk.  */
static bool
addnames (node_t n, void *data)
{
    const tree_t *x = N (n);
    nums_t *names = data;
    uint32_t before = names->n;

    if (x->kind == n_alt)
    {
        /* All of them have the same names.  */
        each (y, x->a)
        {
            names->n = before;
            addnames (y, data);
        }

        return false;
    }

    if (x->kind == n_bind || x->kind >= n_param)
    {
        for (uint32_t i = 0; i < before; i++)
            if (names->at[i] == x->a)
                report (x->pos, "there already is a `%s` here", textof (x->a));

        if (!isspliced (x->a) && x->a != name__)
            push (names, x->a);
    }

    return x->kind < n_param && anypart (n, addnames, data);
}

list_t
differing (list_t l)
{
    static nums_t names;

    names.n = 0;

    each (n, l)
        addnames (n, &names);

    return l;
}

node_t
wholepattern (void)
{
    node_t n = readpattern ();

    /* Most of them are one name.  */
    if (n && N (n)->kind != n_bind)
        differing (listof (&n, 1));

    return n;
}
