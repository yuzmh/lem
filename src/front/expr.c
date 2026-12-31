/* expr.c - Reads expressions and blocks.

   Part of the LEM project, under the MIT License.
   SPDX-License-Identifier: MIT.  */

#include "front/parse.h"
#include <string.h>

/* Expressions.  */

static node_t readbinary (int level);
static node_t behind (node_t n, int level);

/* Return values with commas between them, up to the token END.  */
list_t
readvalues (uint8_t end, const char *want)
{
    uint32_t start = p.stack.n;
    bool nonew = p.nonew;

    p.nonew = false;

    while (p.now.kind != end)
    {
        bool isoff = false;

        /* An argument or an element can depend on a `when`.  */
        if (p.now.kind == k_hash)
        {
            uint32_t pos = p.now.pos;
            list_t attrs = readattrs (false);

            isoff = p.isoff;

            node_t n = readexpr ();

            if (countof (attrs))
                n = addnode (n_with, 0, pos, attrs, n, 0, 0);

            if (!isoff)
                push (&p.stack, n);
        }
        else
        {
            bool isasm = p.isasm;
            uint32_t pos = p.now.pos;

            /* `in` is a word, and only a name here.  */
            if (isasm && p.now.kind == k_in)
            {
                p.now.kind = k_name;
                p.now.value = symof ("in");
            }

            p.isasm = false;

            node_t n = readexpr ();

            if (isasm && p.now.kind != k_comma && p.now.kind != end)
                n = addnode (n_reg, 0, pos, n, readexpr (), 0, 0);

            p.isasm = isasm;
            push (&p.stack, n);
        }

        if (!accept (k_comma))
            break;
    }

    expect (end, want);
    p.nonew = nonew;

    return since (start);
}

/* Return a condition: values and `let pattern = value`, with `&&` between.
   With NONEW, a block follows it.  */
static node_t
readcond (bool nonew)
{
    bool old = p.nonew, haslet = false;
    node_t n = 0;

    p.nonew = nonew;

    do
    {
        uint32_t pos = p.now.pos;
        node_t x;

        if (accept (k_let))
        {
            haslet = true;
            x = wholepattern ();
            expect (k_set, "`=`");
            x = addnode (n_is, 0, pos, x, readbinary (4), 0, 0);
        }
        else
            x = readbinary (4);

        n = n ? addnode (n_bin, o_both, pos, n, x, 0, 0) : x;
    } while (accept (k_both));

    if (haslet && p.now.kind == k_either)
        fail (p.now.pos, "a condition with `let` can only have `&&`");

    n = behind (n, 0);
    p.nonew = old;

    return n;
}

/* Return what follows `if`.  */
static node_t
choice (void)
{
    uint32_t pos = p.now.pos;

    deeper ();
    expect (k_if, "`if`");

    node_t cond = readcond (true), yes = readblock (), no = 0;

    if (accept (k_else))
        no = p.now.kind == k_if ? choice () : readblock ();

    p.depth--;

    return addnode (n_if, 0, pos, cond, yes, no, 0);
}

/* Return an arm of a match, or 0 if its `when` does not hold.  */
static node_t
readarm (void)
{
    onlywhen (readattrs (false));

    bool isoff = p.isoff;
    uint32_t pos = p.now.pos;
    node_t x = wholepattern (), cond = accept (k_if) ? readcond (false) : 0;

    expect (k_then, "`=>`");

    node_t value = p.now.kind == k_begin ? readblock () : readexpr ();

    x = addnode (n_arm, 0, pos, x, cond, value, 0);

    return isoff ? 0 : x;
}

/* Return the arms of a match on the value N.  */
static node_t
arms (uint32_t pos, node_t n)
{
    uint32_t start = p.stack.n;
    bool nonew = p.nonew;

    p.nonew = false;
    expect (k_begin, "`{`");

    while (p.now.kind != k_finish)
    {
        node_t x = 0;
        bool isarms = false;

        if (p.now.kind == k_dollar)
        {
            /* Arms that a macro made, or a pattern.  */
            struct parser old = p;
            uint32_t at = nodes.n;

            x = splice ();
            /* What follows a pattern, and never a list of arms.  */
            isarms = p.now.kind != k_begin && p.now.kind != k_open
                     && p.now.kind != k_then && p.now.kind != k_or
                     && p.now.kind != k_if && p.now.kind != k_path
                     && p.now.kind != k_to && p.now.kind != k_upto;

            if (!isarms)
            {
                p = old;
                nodes.n = at;
            }
        }

        if (!isarms)
            x = readarm ();

        if (x)
            push (&p.stack, x);

        /* An arm that ends with braces needs no comma.  */
        if (!accept (k_comma) && !isarms && p.last
            && p.base[p.last - p.pos - 1] != '}')
            break;
    }

    expect (k_finish, "`}`");
    p.nonew = nonew;

    return addnode (n_match, 0, pos, n, since (start), 0, 0);
}

/* Pass a group in braces, or one token.  */
static void
skip (void)
{
    uint32_t depth = 0;

    do
    {
        uint8_t kind = p.now.kind;

        depth += kind == k_open || kind == k_left || kind == k_begin;
        depth -= depth
                 && (kind == k_close || kind == k_right || kind == k_finish);
        nexttoken ();
    } while (depth && p.now.kind != k_end);
}

/* Return whether an argument of a macro is a type that is no expression.  */
static bool
istype (void)
{
    struct parser old = p;
    bool is = false;

    while (p.now.kind == k_and || p.now.kind == k_both || p.now.kind == k_mut)
        nexttoken ();

    if (p.now.kind == k_mul)
        is = p.next.kind == k_const || p.next.kind == k_mut;
    else if (p.now.kind == k_fn)
        is = true;
    else if (isword ("dyn") && (p.next.kind == k_name || p.next.kind == k_fn))
        is = true;
    else if (p.now.kind == k_left || p.now.kind == k_open)
    {
        /* What is inside tells it.  */
        uint8_t end = p.now.kind == k_left ? k_right : k_close;

        nexttoken ();

        while (p.now.kind != end && p.now.kind != k_end && !is)
        {
            is = istype ();

            while (p.now.kind != end && p.now.kind != k_end
                   && p.now.kind != k_comma)
                skip ();

            if (p.now.kind == k_comma)
                nexttoken ();
        }
    }
    else if (p.now.kind == k_name)
    {
        /* `Name<...>` is one if nothing but a comma or an end follows.  */
        nexttoken ();

        while (p.now.kind == k_path && p.next.kind == k_name)
        {
            nexttoken ();
            nexttoken ();
        }

        int depth = 0;

        if (p.now.kind == k_lt)
            do
            {
                depth += p.now.kind == k_lt;
                depth -= p.now.kind == k_gt ? 1 : p.now.kind == k_shr ? 2 : 0;

                if (p.now.kind == k_semi || p.now.kind == k_finish
                    || p.now.kind == k_end)
                    break;

                if (p.now.kind == k_open || p.now.kind == k_left
                    || p.now.kind == k_begin)
                    skip ();
                else
                    nexttoken ();

                is = depth <= 0;
            } while (depth > 0);

        is &= p.now.kind == k_comma || p.now.kind == k_close
              || p.now.kind == k_right || p.now.kind == k_semi;
    }

    p = old;

    return is;
}

list_t
readtrees (void)
{
    uint32_t start = p.stack.n;
    bool nonew = p.nonew;

    p.nonew = false;

    while (p.now.kind != k_close)
    {
        node_t n = istype () ? readtype () : readexpr ();

        push (&p.stack, n);

        if (!accept (k_comma))
            break;
    }

    expect (k_close, "`)`");
    p.nonew = nonew;

    return since (start);
}

/* What a quotation has.  */
enum
{
    q_block,
    q_items,
    q_arms,
    q_fields
};

/* Return what the quotation is that begins here.  Its first tokens tell it, and
   nobody has to write it.  */
static int
quoted (void)
{
    struct parser old = p;
    int kind = q_block;

    nexttoken ();

    while (p.now.kind == k_hash)
    {
        nexttoken ();
        skip ();
    }

    bool issplice = p.now.kind == k_dollar;

    if (issplice)
        nexttoken ();

    if (issplice || p.now.kind == k_name)
    {
        skip ();

        if (p.now.kind == k_colon)
            kind = q_fields;
    }

    switch (p.now.kind)
    {
    case k_dollar:
    case k_hash:
        if (issplice)
            kind = q_items;
        break;
    case k_struct:
    case k_enum:
    case k_impl:
    case k_trait:
    case k_mod:
    case k_static:
    case k_const:
    case k_macro:
    case k_use:
    case k_extern:
    case k_type:
    case k_pub:
    case k_fn:
        kind = q_items;
    }

    /* Only arms have a `=>` outside of all braces.  */
    if (kind == q_block)
    {
        p = old;
        nexttoken ();

        while (p.now.kind != k_finish && p.now.kind != k_end
               && p.now.kind != k_then && p.now.kind != k_semi)
            skip ();

        if (p.now.kind == k_then)
            kind = q_arms;
    }

    p = old;

    return kind;
}

/* Return the trees of a quotation, and pass its braces.  */
static node_t
readquote (void)
{
    uint32_t pos = p.now.pos, start = p.stack.n;
    bool nonew = p.nonew, wasquote = p.isquote;
    int kind = quoted ();

    if (wasquote)
        fail (pos, "a quotation cannot be in another one");

    node_t n;

    p.isquote = true;

    if (kind == q_block)
    {
        n = readblock ();

        /* A block with one value is only this value.  */
        if (!countof (N (n)->a) && N (n)->b && !N (n)->c)
            n = N (n)->b;
    }
    else
    {
        nexttoken ();
        p.nonew = false;

        if (kind == q_fields)
            n = addnode (n_items, 0, pos, inits (false, NULL), 0, 0, 0);
        else
        {
            while (p.now.kind != k_finish)
            {
                n = kind == q_items ? readitem (0) : readarm ();

                if (n)
                    push (&p.stack, n);

                if (kind == q_arms)
                    accept (k_comma);
            }

            nexttoken ();
            n = addnode (n_items, 0, pos, since (start), 0, 0, 0);
        }
    }

    p.nonew = nonew;
    p.isquote = false;

    return n;
}

/* Return a closure, whose parameters are patterns.  */
static node_t
readclosure (void)
{
    uint32_t pos = p.now.pos, start = p.stack.n;

    if (!accept (k_either))
    {
        nexttoken ();

        while (p.now.kind != k_or)
        {
            uint32_t at = p.now.pos;
            node_t x = onepattern ();
            node_t t = accept (k_colon) ? readtype () : 0;

            push (&p.stack, addnode (n_let, 0, at, x, t, 0, 0));

            if (!accept (k_comma))
                break;
        }

        expect (k_or, "`|`");
    }

    list_t params = differing (since (start));
    node_t t = accept (k_arrow) ? readtype () : 0;

    /* With a type, the result needs braces, as the type has no end.  */
    return addnode (n_closure, 0, pos, params, t,
                    t ? readblock () : readexpr (), 0);
}

/* Return the loop here, or a block that `break` can leave, called LABEL.  */
static node_t
readloop (sym_t label)
{
    uint32_t pos = p.now.pos;
    uint8_t kind = p.now.kind;

    if (kind == k_begin)
        return addnode (n_loop, 1, pos, readblock (), label, 0, 0);

    if (kind != k_while && kind != k_loop && kind != k_for)
        missing ("a loop or a block");

    nexttoken ();

    if (kind == k_loop)
        return addnode (n_loop, 0, pos, readblock (), label, 0, 0);

    if (kind == k_while)
    {
        node_t cond = readcond (true);

        return addnode (n_while, 0, pos, cond, readblock (), label, 0);
    }

    node_t x = wholepattern ();
    bool nonew = p.nonew;

    expect (k_in, "`in`");
    p.nonew = true;

    node_t from = readexpr ();

    p.nonew = nonew;

    return addnode (n_for, 0, pos, x, from, readblock (), label);
}

/* Return the label here, or 0.  */
static sym_t
readlabel (void)
{
    sym_t s = p.now.value;

    return accept (k_label) ? s : 0;
}

/* Return an expression that is not made of others by operators.  */
static node_t
primary (void)
{
    uint32_t pos = p.now.pos, start = p.stack.n;
    bool nonew = p.nonew;

    switch (p.now.kind)
    {
    case k_int:
    case k_float:
    case k_text:
    case k_true:
    case k_false:
        return readliteral ();

    case k_open:
    {
        nexttoken ();
        p.nonew = false;

        bool iscomma = readseq (readexpr, k_close, "`)`");

        p.nonew = nonew;

        if (p.stack.n == start + 1 && !iscomma)
            return p.stack.at[--p.stack.n];

        return addnode (n_tuple, 0, pos, since (start), 0, 0, 0);
    }

    case k_left:
    {
        nexttoken ();
        p.nonew = false;

        bool isempty = accept (k_right);
        node_t n
            = isempty ? addnode (n_array, 0, pos, 0, 0, 0, 0) : readexpr ();

        if (!isempty && accept (k_semi))
        {
            n = addnode (n_repeat, 0, pos, n, readexpr (), 0, 0);
            expect (k_right, "`]`");
        }
        else if (!isempty)
        {
            push (&p.stack, n);

            while (accept (k_comma) && p.now.kind != k_right)
            {
                n = readexpr ();
                push (&p.stack, n);
            }

            expect (k_right, "`]`");
            n = addnode (n_array, 0, pos, since (start), 0, 0, 0);
        }

        p.nonew = nonew;

        return n;
    }

    case k_begin:
        return readblock ();

    case k_hash:
    {
        list_t attrs = readattrs (false);

        if (p.isoff)
            fail (pos, "a value has to be there; use `if when!(...)`");

        return addnode (n_with, 0, pos, attrs, readexpr (), 0, 0);
    }

    case k_if:
        return choice ();

    case k_label:
    {
        sym_t label = p.now.value;

        nexttoken ();
        expect (k_colon, "`:`");

        return readloop (label);
    }

    case k_while:
    case k_loop:
    case k_for:
        return readloop (0);

    case k_match:
    {
        nexttoken ();
        p.nonew = true;

        node_t n = readexpr ();

        p.nonew = nonew;

        return arms (pos, n);
    }

    case k_break:
    case k_return:
    {
        uint8_t kind = p.now.kind == k_break ? n_break : n_return;

        nexttoken ();

        sym_t label = kind == n_break ? readlabel () : 0;
        bool isbare = p.now.kind == k_semi || p.now.kind == k_finish
                      || p.now.kind == k_comma || p.now.kind == k_close;

        return addnode (kind, 0, pos, isbare ? 0 : readexpr (), label, 0, 0);
    }

    case k_yield:
    {
        nexttoken ();

        bool iseach = isword ("each") && p.next.kind != k_semi
                      && p.next.kind != k_dot && p.next.kind != k_open;

        if (iseach)
            nexttoken ();

        bool isbare = p.now.kind == k_semi || p.now.kind == k_finish;

        return addnode (n_yield, iseach, pos, isbare ? 0 : readexpr (), 0, 0,
                        0);
    }

    case k_or:
    case k_either:
        return readclosure ();

    case k_continue:
        nexttoken ();
        return addnode (n_continue, 0, pos, readlabel (), 0, 0, 0);

    case k_dollar:
    case k_name:
    {
        if (isword ("quote") && p.next.kind == k_begin)
        {
            nexttoken ();
            return addnode (n_quote, 0, pos, readquote (), 0, 0, 0);
        }

        node_t n = readpath (false);

        if (p.now.kind == k_not && p.next.kind == k_open)
        {
            nexttoken ();
            nexttoken ();

            bool wasasm = p.isasm, isname = N (n)->kind == n_name;
            const char *name = isname && !N (n)->c && !isspliced (N (n)->a)
                                   ? textof (N (n)->a)
                                   : "";

            p.isasm = !strcmp (name, "asm");

            list_t args = p.isasm ? readvalues (k_close, "`)`") : readtrees ();

            p.isasm = wasasm;

            /* The same as #[when(...)], as a value.  */
            if (!strcmp (name, "when"))
            {
                if (countof (args) != 1)
                    fail (pos, "write `when!(condition)`");

                return addnode (n_bool, 0, pos, isgiven (itemof (args, 0)), 0,
                                0, 0);
            }

            return addnode (n_macro, 0, pos, n, args, 0, 0);
        }

        if (p.now.kind == k_begin && !p.nonew)
        {
            nexttoken ();
            p.nonew = false;

            list_t l = inits (false, NULL);

            p.nonew = nonew;

            return addnode (n_new, 0, pos, n, l, 0, 0);
        }

        return n;
    }

    default:
        missing ("a value");
    }

    return 0;
}

/* Return what is in `[]`: also a range that has no first or last number.  */
static node_t
readindex (void)
{
    uint32_t pos = p.now.pos;
    node_t low = p.now.kind == k_to ? 0 : readexpr ();

    if (!accept (k_to))
        return low;

    node_t high = p.now.kind == k_right ? 0 : readbinary (0);

    return addnode (n_range, 0, pos, low, high, 0, 0);
}

/* Return N with the calls, fields and indices behind it.  */
static node_t
postfix (node_t n)
{
    for (;;)
    {
        uint32_t pos = p.now.pos;

        switch (p.now.kind)
        {
        case k_open:
            nexttoken ();
            n = addnode (n_call, 0, pos, n, readvalues (k_close, "`)`"), 0, 0);
            break;

        case k_left:
        {
            bool nonew = p.nonew;

            nexttoken ();
            p.nonew = false;
            n = addnode (n_index, 0, pos, n, readindex (), 0, 0);
            p.nonew = nonew;
            expect (k_right, "`]`");
            break;
        }

        case k_try:
            nexttoken ();
            n = addnode (n_try, 0, pos, n, 0, 0, 0);
            break;

        case k_dot:
        {
            nexttoken ();
            pos = p.now.pos;

            if (p.now.kind == k_int)
            {
                /* A part of a tuple.  */
                sym_t s = symof (print ("%u", (unsigned)ints.at[p.now.value]));

                nexttoken ();
                n = addnode (n_field, 0, pos, n, s, 0, 0);
                break;
            }

            /* `type` is a word, and only a name here.  */
            if (p.now.kind == k_type)
            {
                p.now.kind = k_name;
                p.now.value = symof ("type");
            }

            sym_t s = readname ("the name of a field");
            list_t args = 0;

            if (p.now.kind == k_path)
            {
                nexttoken ();
                expect (k_lt, "`<`");
                args = readargs_ ();

                if (p.now.kind != k_open)
                    missing ("`(`");
            }

            if (accept (k_open))
            {
                list_t l = readvalues (k_close, "`)`");

                n = addnode (n_method, 0, pos, n, s, l, args);
            }
            else
                n = addnode (n_field, 0, pos, n, s, 0, 0);

            break;
        }

        default:
            return n;
        }
    }
}

/* Return an operand with the operators before it.  */
static node_t
unary (void)
{
    uint32_t pos = p.now.pos;
    node_t n;

    deeper ();

    switch (p.now.kind)
    {
    case k_sub:
        nexttoken ();
        n = addnode (n_un, o_neg, pos, unary (), 0, 0, 0);
        break;

    case k_not:
        nexttoken ();
        n = addnode (n_un, o_not, pos, unary (), 0, 0, 0);
        break;

    case k_mul:
        nexttoken ();
        n = addnode (n_deref, 0, pos, unary (), 0, 0, 0);
        break;

    case k_both:
    case k_and:
        n = readref (unary);
        break;

    default:
        n = postfix (primary ());
    }

    p.depth--;

    return n;
}

/* How strongly each operator binds, from o_add to o_either.  */
static const uint8_t binds[]
    = { 9, 9, 10, 10, 10, 7, 5, 6, 8, 8, 4, 4, 4, 4, 4, 4, 9, 9, 10, 4, 3, 2 };

/* Return an expression whose operators bind at least like LEVEL.  */
static node_t
readbinary (int level)
{
    return behind (unary (), level);
}

/* Return N with the operators behind it that bind at least like LEVEL.  */
static node_t
behind (node_t n, int level)
{
    for (;;)
    {
        uint32_t pos = p.now.pos;

        if (p.now.kind == k_as)
        {
            nexttoken ();
            n = addnode (n_cast, 0, pos, n, readtype (), 0, 0);
            continue;
        }

        if (p.now.kind < k_add || p.now.kind > k_either)
            return n;

        op_t op = (op_t)(p.now.kind - k_add);
        int next = binds[op];

        if (next < level)
            return n;

        nexttoken ();

        node_t right = readbinary (next + 1);

        if (next == 4 && p.now.kind >= k_add && p.now.kind <= k_either
            && binds[p.now.kind - k_add] == 4)
            fail (p.now.pos, "comparisons cannot follow one another; use `&&`");

        n = addnode (n_bin, op, pos, n, right, 0, 0);
    }
}

/* Return whether a value for N is taken apart.  */
static bool
isapart (node_t n)
{
    uint8_t kind = N (n)->kind;

    return kind == n_tuple || kind == n_array || kind == n_new
           || kind == n_call;
}

/* Return a pattern with a new name for each place in N, and put what sets
   these on the stack with ISSET.  */
static node_t
targets (node_t n, bool isset)
{
    const tree_t *x = N (n);

    if (iswild (n))
        return addnode (n_any, 0, x->pos, 0, 0, 0, 0);

    if (!isapart (n))
    {
        sym_t name = symof (print ("value %u", n));

        if (isset)
            push (&p.stack,
                  addnode (n_set, 0, x->pos, n,
                           addnode (n_name, 0, x->pos, name, 0, 0, 0), 0, 0));

        return addnode (n_bind, 0, x->pos, name, 0, 0, 0);
    }

    list_t from = x->kind == n_new || x->kind == n_call ? x->b : x->a;
    uint32_t parts[countof (from) + 1];

    each (y, from)
        parts[i_y] = x->kind != n_new
                         ? targets (y, isset)
                         : addnode (n_init, 0, N (y)->pos, N (y)->a,
                                    targets (N (y)->b, isset), 0, 0);

    list_t all = listof (parts, countof (from));

    return x->kind == n_new    ? addnode (n_fields, 0, x->pos, x->a, all, 0, 0)
           : x->kind == n_call ? addnode (n_part, 0, x->pos, x->a, all, 0, 0)
                               : addnode (x->kind, 0, x->pos, all, 0, 0, 0);
}

/* Put what names the parts of VALUE for the places in N on the stack.  Two
   tuples need not be made, so a number still gets the type of its place.  */
static void
nameall (node_t n, node_t value)
{
    const tree_t *x = N (n), *y = N (value);

    if (x->kind != y->kind || (x->kind != n_tuple && x->kind != n_array)
        || countof (x->a) != countof (y->a))
        push (&p.stack,
              addnode (n_let, 0, x->pos, targets (n, false), 0, value, 0));
    else
        each (z, x->a)
            nameall (z, itemof (y->a, i_z));
}

/* Return what sets the places in N to the parts of VALUE.  This block has no
   end, unlike one of the program.  */
static node_t
setall (node_t n, node_t value, uint32_t pos)
{
    uint32_t start = p.stack.n;

    nameall (n, value);
    targets (n, true);

    return addnode (n_block, 0, pos, since (start), 0, 0, 0);
}

node_t
readexpr (void)
{
    deeper ();

    node_t n = readbinary (0);
    uint32_t pos = p.now.pos;

    /* `a[1..]` ends here, which `readindex` knows.  */
    if ((p.now.kind == k_to && p.next.kind != k_right) || p.now.kind == k_upto)
    {
        bool isupto = p.now.kind == k_upto;

        nexttoken ();
        n = addnode (n_range, isupto, pos, n, readbinary (0), 0, 0);
    }
    else if (accept (k_set))
    {
        node_t value = readexpr ();

        n = isapart (n) ? setall (n, value, pos)
                        : addnode (n_set, 0, pos, n, value, 0, 0);
    }
    else if (p.now.kind >= k_setadd && p.now.kind <= k_setmulw)
    {
        uint8_t op = p.now.kind <= k_setshr
                         ? p.now.kind - k_setadd + 1
                         : p.now.kind - k_setaddw + o_addw + 1;

        nexttoken ();
        n = addnode (n_set, op, pos, n, readexpr (), 0, 0);
    }

    p.depth--;

    return n;
}

/* Return whether N needs no `;` as a statement.  */
static bool
isclosed (node_t n)
{
    switch (N (n)->kind)
    {
    case n_with:
        return isclosed (N (n)->b);
    case n_block:
        return N (n)->d;
    case n_if:
    case n_while:
    case n_loop:
    case n_for:
    case n_match:
        return true;
    }

    return false;
}

/* Return a statement, or an expression in LAST if the block ends with it.  */
static node_t
statement (node_t *last)
{
    uint32_t pos = p.now.pos;

    if (p.now.kind == k_hash)
    {
        deeper ();

        list_t attrs = readattrs (false);
        bool isoff = p.isoff, isown = isitem ();
        node_t n = isown ? itemwith (attrs, 0) : statement (last);

        p.depth--;

        /* A statement that is not there is an empty block.  */
        if (isoff)
        {
            *last = 0;
            return addnode (n_block, 0, pos, 0, 0, 0, pos);
        }

        if (!countof (attrs) || isown)
            return n;

        if (!*last)
            return addnode (n_with, 0, pos, attrs, n, 0, 0);

        *last = addnode (n_with, 0, pos, attrs, *last, 0, 0);

        return 0;
    }

    if (isitem ())
        return readitem (0);

    if (accept (k_let))
    {
        node_t x = wholepattern ();
        node_t t = accept (k_colon) ? readtype () : 0;
        node_t value = accept (k_set) ? readexpr () : 0;
        node_t other = value && accept (k_else) ? readblock () : 0;

        expect (k_semi, "`;`");

        return addnode (n_let, 0, pos, x, t, value, other);
    }

    /* A statement that ends with a brace is complete: `if a {} *b = 1`.  */
    bool isbrace = p.now.kind == k_begin || p.now.kind == k_if
                   || p.now.kind == k_while || p.now.kind == k_loop
                   || p.now.kind == k_for || p.now.kind == k_match
                   || p.now.kind == k_label;
    node_t n = isbrace && p.now.kind != k_begin ? primary ()
               : isbrace                        ? readblock ()
                                                : readexpr ();

    if (isbrace && p.now.kind == k_dot)
        n = postfix (n);

    if (p.now.kind == k_finish)
        *last = n;
    else if (!accept (k_semi) && !isclosed (n))
        missing ("`;`");

    return n;
}

node_t
readblock (void)
{
    uint32_t pos = p.now.pos, start = p.stack.n;
    bool nonew = p.nonew;
    node_t last = 0;

    deeper ();
    expect (k_begin, "`{`");
    p.nonew = false;

    list_t attrs = readattrs (true);
    bool hasitems = false;

    while (p.now.kind != k_finish && !last)
    {
        if (accept (k_semi))
            continue;

        node_t n = statement (&last);

        if (last)
            break;

        hasitems |= N (n)->kind >= n_fn;
        push (&p.stack, n);
    }

    uint32_t end = p.now.pos;

    expect (k_finish, "`}`");
    p.nonew = nonew;
    p.depth--;

    return addnode (n_block, hasitems, pos, since (start), last, attrs, end);
}
