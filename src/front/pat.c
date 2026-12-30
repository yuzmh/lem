/* pat.c - Reads types and patterns.

   Part of the LEM project, under the MIT License.
   SPDX-License-Identifier: MIT.  */

#include "front/parse.h"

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
        /* Two references.  */
        p.now.kind = k_and;
        p.now.pos++;
        n = addnode (n_ref, 0, pos, readtype (), 0, 0, 0);
        break;

    case k_and:
    {
        nexttoken ();

        bool ismut = accept (k_mut);

        n = addnode (n_ref, ismut, pos, readtype (), 0, 0, 0);
        break;
    }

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
        bool iscomma = true;

        nexttoken ();

        while (p.now.kind != k_close && iscomma)
        {
            node_t part = readtype ();

            push (&p.stack, part);
            iscomma = accept (k_comma);
        }

        expect (k_close, "`)`");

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

        while (p.now.kind != k_close)
        {
            node_t part = readtype ();

            push (&p.stack, part);

            if (!accept (k_comma))
                break;
        }

        expect (k_close, "`)`");
        n = accept (k_arrow) ? readtype ()
                             : addnode (n_tuple, 0, pos, 0, 0, 0, 0);
        push (&p.stack, n);
        n = addnode (n_sign, 0, pos, since (start), 0, 0, 0);
        break;
    }

    case k_dollar:
    case k_name:
        if (isword ("dyn") && p.next.kind == k_name)
        {
            nexttoken ();
            n = addnode (n_dyn, 0, pos, readpath (true), 0, 0, 0);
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

/* Return `name: X`, or only `name`, up to the token END.  X is a value or a
   pattern.  OPEN gets whether the list ends with `..`.  */
list_t
inits (bool ispattern, bool *open)
{
    uint32_t start = p.stack.n;

    while (p.now.kind != k_finish)
    {
        onlywhen (readattrs (false));

        bool isoff = p.isoff;
        uint32_t pos = p.now.pos;

        if (ispattern && accept (k_to))
        {
            *open = true;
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

/* Return a number, a text or a word in a pattern.  */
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

/* Return a pattern without `|`.  */
node_t
onepattern (void)
{
    uint32_t pos = p.now.pos, start = p.stack.n;

    switch (p.now.kind)
    {
    case k_mut:
        nexttoken ();
        return addnode (n_bind, 1, pos, readname ("a name"), 0, 0, 0);

    case k_dollar:
    case k_name:
    {
        if (isword ("_"))
        {
            nexttoken ();
            return addnode (n_any, 0, pos, 0, 0, 0, 0);
        }

        node_t n = readpath (false);

        if (accept (k_open))
        {
            while (p.now.kind != k_close)
            {
                node_t part = readpattern ();

                push (&p.stack, part);

                if (!accept (k_comma))
                    break;
            }

            expect (k_close, "`)`");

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
            return addnode (n_bind, 0, pos, splicedname (N (n)->a), 0, 0, 0);

        /* A name alone may be a constant or a variant, too, which only its
           declaration tells.  */
        if (!N (n)->c && !N (n)->b)
            return addnode (n_bind, 0, pos, N (n)->a, 0, 0, 0);

        return addnode (n_part, 0, pos, n, 0, 0, 0);
    }

    case k_open:
        nexttoken ();

        while (p.now.kind != k_close)
        {
            node_t part = readpattern ();

            push (&p.stack, part);

            if (!accept (k_comma))
                break;
        }

        expect (k_close, "`)`");

        return addnode (n_tuple, 0, pos, since (start), 0, 0, 0);

    default:
    {
        node_t n = readliteral ();

        if (p.now.kind == k_to || p.now.kind == k_upto)
        {
            bool isupto = p.now.kind == k_upto;

            nexttoken ();
            n = addnode (n_range, isupto, pos, n, readliteral (), 0, 0);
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
