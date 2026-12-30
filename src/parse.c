/* parse.c - Trees, with a parser written by hand.

   Part of the LEM project, under the MIT License.
   SPDX-License-Identifier: MIT

   The parser never needs more than two tokens.  The first error ends the file,
   so that nothing is guessed.  */

#include "lem.h"
#include <string.h>

__typeof__ (nodes) nodes;
__typeof__ (lists) lists;

/* The fields of each kind of tree, as in `treekinds`.  */
static const char *const shapes[] = { "____",
#define x(name, fields) fields,
                                      treekinds (x)
#undef x
};

/* The state of the parser: two tokens, and the text behind them.  */
static struct
{
    const char *cursor, *base;
    uint32_t pos;
    tok_t now, next;
    uint32_t last;  /* The end of the token before.  */
    bool nonew;     /* A `{` does not begin the fields of a struct here.  */
    uint32_t depth; /* How deep trees are nested.  */
    nums_t stack;   /* The parts of lists that are not complete.  */
} p;

/* Deeper trees could take the whole stack of the compiler.  */
#define mostdepth 256

list_t
listof (const uint32_t *at, uint32_t n)
{
    if (!n)
        return 0;

    list_t l = lists.n;

    lists.at[l] = n;
    memcpy (lists.at + l + 1, at, n * sizeof *at);
    lists.n += n + 1;

    return l;
}

node_t
addnode (uint8_t kind, uint8_t op, uint32_t pos, uint32_t a, uint32_t b,
         uint32_t c, uint32_t d)
{
    nodes.at[nodes.n] = (tree_t){
        .kind = kind, .op = op, .pos = pos, .a = a, .b = b, .c = c, .d = d
    };

    return nodes.n++;
}

/* Return a list of the parts since START, and forget them.  */
static list_t
since (uint32_t start)
{
    list_t l = listof (p.stack.at + start, p.stack.n - start);

    p.stack.n = start;

    return l;
}

/* Move to the next token.  */
static void
step (void)
{
    p.last = p.now.end;
    p.now = p.next;
    p.next = lex (&p.cursor, p.base, p.pos);
}

/* Return the text of the token T.  */
static const char *
show (tok_t t)
{
    if (t.kind == k_end)
        return "the end of the file";

    return print ("`%.*s`", (int)(t.end - t.pos), p.base + (t.pos - p.pos));
}

/* Fail because WANT is missing.  */
static void
missing (const char *want)
{
    if (p.now.kind == k_bad)
        fail (p.now.pos, "this is not a token of LEM");

    fail (p.now.pos, "expected %s before %s", want, show (p.now));
}

/* Return whether the token is KIND, and pass it if it is.  */
static bool
accept (uint8_t kind)
{
    if (p.now.kind != kind)
        return false;

    step ();

    return true;
}

/* Pass a token of KIND, which is written as WANT.  */
static void
expect (uint8_t kind, const char *want)
{
    if (!accept (kind))
        missing (want);
}

/* Pass a name and return it.  WHAT tells what it is for.  */
static sym_t
name (const char *what)
{
    sym_t s = p.now.value;

    if (p.now.kind != k_name)
        missing (what);

    step ();

    return s;
}

/* Return whether the token is a name with this TEXT.  */
static bool
isword (const char *text)
{
    return p.now.kind == k_name && !strcmp (textof (p.now.value), text);
}

/* Pass a `>`, which may be the first half of `>>`.  */
static void
closeangle (void)
{
    if (p.now.kind == k_shr)
    {
        p.now.kind = k_gt;
        p.now.pos++;
    }
    else
        expect (k_gt, "`>`");
}

static node_t type (void);
static node_t pattern (void);
static node_t expr (void);
static node_t block (void);
static node_t item (bool isinner);
static list_t attributes (bool isinner);

/* Go one level deeper.  */
static void
deeper (void)
{
    if (++p.depth > mostdepth)
        fail (p.now.pos, "this is nested too deeply");
}

/* Return the arguments up to `>`: types, or numbers.  */
static list_t
arguments (void)
{
    uint32_t start = p.stack.n;

    while (p.now.kind != k_gt && p.now.kind != k_shr)
    {
        node_t n;

        if (p.now.kind == k_begin)
            n = block ();
        else if (p.now.kind == k_int || p.now.kind == k_true
                 || p.now.kind == k_false)
        {
            bool istrue = p.now.kind == k_true;

            n = p.now.kind == k_int
                    ? addnode (n_int, 0, p.now.pos, p.now.value, p.now.suffix,
                               0, 0)
                    : addnode (n_bool, 0, p.now.pos, istrue, 0, 0, 0);
            step ();
        }
        else
            n = type ();

        push (&p.stack, n);

        if (!accept (k_comma))
            break;
    }

    closeangle ();

    return since (start);
}

/* Return a path.  In an expression, arguments need `::` before them.  */
static node_t
path (bool istype)
{
    node_t n = 0;

    do
    {
        uint32_t pos = p.now.pos;
        sym_t s = name ("a name");
        list_t args = 0;

        if (istype && accept (k_lt))
            args = arguments ();
        else if (p.now.kind == k_path && p.next.kind == k_lt)
        {
            step ();
            step ();
            args = arguments ();
        }

        n = addnode (n_name, 0, pos, s, args, n, 0);
    } while (accept (k_path));

    return n;
}

/* Types.  */

static node_t
type (void)
{
    uint32_t pos = p.now.pos;
    node_t n;

    deeper ();

    switch (p.now.kind)
    {
    case k_both:
        /* Two references.  */
        p.now.kind = k_and;
        p.now.pos++;
        n = addnode (n_ref, 0, pos, type (), 0, 0, 0);
        break;

    case k_and:
    {
        step ();

        bool ismut = accept (k_mut);

        n = addnode (n_ref, ismut, pos, type (), 0, 0, 0);
        break;
    }

    case k_mul:
    {
        step ();

        bool ismut = accept (k_mut);

        if (!ismut)
            expect (k_const, "`const` or `mut`");

        n = addnode (n_ptr, ismut, pos, type (), 0, 0, 0);
        break;
    }

    case k_left:
        step ();
        n = type ();

        if (accept (k_semi))
            n = addnode (n_repeat, 0, pos, n, expr (), 0, 0);
        else
            n = addnode (n_slice, 0, pos, n, 0, 0, 0);

        expect (k_right, "`]`");
        break;

    case k_open:
    {
        uint32_t start = p.stack.n;
        bool iscomma = true;

        step ();

        while (p.now.kind != k_close && iscomma)
        {
            node_t part = type ();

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

    case k_name:
        n = path (true);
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
static list_t
inits (bool ispattern, bool *open)
{
    uint32_t start = p.stack.n;

    while (p.now.kind != k_finish)
    {
        uint32_t pos = p.now.pos;

        if (ispattern && accept (k_to))
        {
            *open = true;
            break;
        }

        bool ismut = ispattern && accept (k_mut);
        sym_t s = name ("the name of a field");
        node_t x;

        if (!ismut && accept (k_colon))
            x = ispattern ? pattern () : expr ();
        else
            x = addnode (ispattern ? n_bind : n_name, ismut, pos, s, 0, 0, 0);

        push (&p.stack, addnode (n_init, 0, pos, s, x, 0, 0));

        if (!accept (k_comma))
            break;
    }

    expect (k_finish, "`}`");

    return since (start);
}

/* Return a number, a text or a word in a pattern.  */
static node_t
literal (void)
{
    tok_t t = p.now;

    step ();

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
            return addnode (n_un, o_neg, t.pos, literal (), 0, 0, 0);
    }

    fail (t.pos, "expected a value before %s", show (t));
}

/* Return a pattern without `|`.  */
static node_t
onepattern (void)
{
    uint32_t pos = p.now.pos, start = p.stack.n;

    switch (p.now.kind)
    {
    case k_mut:
        step ();
        return addnode (n_bind, 1, pos, name ("a name"), 0, 0, 0);

    case k_name:
    {
        if (isword ("_"))
        {
            step ();
            return addnode (n_any, 0, pos, 0, 0, 0, 0);
        }

        node_t n = path (false);

        if (accept (k_open))
        {
            while (p.now.kind != k_close)
            {
                node_t part = pattern ();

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

            step ();

            list_t l = inits (true, &open);

            return addnode (n_fields, open, pos, n, l, 0, 0);
        }

        /* A name alone may be a constant or a variant, too, which only its
           declaration tells.  */
        if (!N (n)->c && !N (n)->b)
            return addnode (n_bind, 0, pos, N (n)->a, 0, 0, 0);

        return addnode (n_part, 0, pos, n, 0, 0, 0);
    }

    case k_open:
        step ();

        while (p.now.kind != k_close)
        {
            node_t part = pattern ();

            push (&p.stack, part);

            if (!accept (k_comma))
                break;
        }

        expect (k_close, "`)`");

        return addnode (n_tuple, 0, pos, since (start), 0, 0, 0);

    default:
    {
        node_t n = literal ();

        if (p.now.kind == k_to || p.now.kind == k_upto)
        {
            bool isupto = p.now.kind == k_upto;

            step ();
            n = addnode (n_range, isupto, pos, n, literal (), 0, 0);
        }

        return n;
    }
    }
}

static node_t
pattern (void)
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

/* Expressions.  */

/* Return values with commas between them, up to the token END.  */
static list_t
values (uint8_t end, const char *want)
{
    uint32_t start = p.stack.n;
    bool nonew = p.nonew;

    p.nonew = false;

    while (p.now.kind != end)
    {
        node_t n = expr ();

        push (&p.stack, n);

        if (!accept (k_comma))
            break;
    }

    expect (end, want);
    p.nonew = nonew;

    return since (start);
}

/* Return a condition: a value, or `let pattern = value`.  */
static node_t
condition (void)
{
    bool nonew = p.nonew;
    uint32_t pos = p.now.pos;
    node_t n;

    p.nonew = true;

    if (accept (k_let))
    {
        node_t x = pattern ();

        expect (k_set, "`=`");
        n = addnode (n_is, 0, pos, x, expr (), 0, 0);
    }
    else
        n = expr ();

    p.nonew = nonew;

    return n;
}

/* Return what follows `if`.  */
static node_t
choice (void)
{
    uint32_t pos = p.now.pos;

    deeper ();
    expect (k_if, "`if`");

    node_t cond = condition (), yes = block (), no = 0;

    if (accept (k_else))
        no = p.now.kind == k_if ? choice () : block ();

    p.depth--;

    return addnode (n_if, 0, pos, cond, yes, no, 0);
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
        uint32_t at = p.now.pos;
        node_t x = pattern (), cond = accept (k_if) ? expr () : 0;

        expect (k_then, "`=>`");

        bool isblock = p.now.kind == k_begin;
        node_t value = isblock ? block () : expr ();

        push (&p.stack, addnode (n_arm, 0, at, x, cond, value, 0));

        if (!accept (k_comma) && !isblock)
            break;
    }

    expect (k_finish, "`}`");
    p.nonew = nonew;

    return addnode (n_match, 0, pos, n, since (start), 0, 0);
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
        return literal ();

    case k_open:
    {
        bool iscomma = true;

        step ();
        p.nonew = false;

        while (p.now.kind != k_close && iscomma)
        {
            node_t n = expr ();

            push (&p.stack, n);
            iscomma = accept (k_comma);
        }

        expect (k_close, "`)`");
        p.nonew = nonew;

        if (p.stack.n == start + 1 && !iscomma)
            return p.stack.at[--p.stack.n];

        return addnode (n_tuple, 0, pos, since (start), 0, 0, 0);
    }

    case k_left:
    {
        step ();
        p.nonew = false;

        if (accept (k_right))
        {
            p.nonew = nonew;
            return addnode (n_array, 0, pos, 0, 0, 0, 0);
        }

        node_t n = expr ();

        if (accept (k_semi))
        {
            n = addnode (n_repeat, 0, pos, n, expr (), 0, 0);
            expect (k_right, "`]`");
        }
        else
        {
            push (&p.stack, n);

            while (accept (k_comma) && p.now.kind != k_right)
            {
                n = expr ();
                push (&p.stack, n);
            }

            expect (k_right, "`]`");
            n = addnode (n_array, 0, pos, since (start), 0, 0, 0);
        }

        p.nonew = nonew;

        return n;
    }

    case k_begin:
        return block ();

    case k_hash:
    {
        list_t attrs = attributes (false);

        return addnode (n_with, 0, pos, attrs, expr (), 0, 0);
    }

    case k_if:
        return choice ();

    case k_while:
    {
        step ();

        node_t cond = condition ();

        return addnode (n_while, 0, pos, cond, block (), 0, 0);
    }

    case k_loop:
        step ();
        return addnode (n_loop, 0, pos, block (), 0, 0, 0);

    case k_for:
    {
        step ();

        node_t x = pattern ();

        expect (k_in, "`in`");
        p.nonew = true;

        node_t from = expr ();

        p.nonew = nonew;

        return addnode (n_for, 0, pos, x, from, block (), 0);
    }

    case k_match:
    {
        step ();
        p.nonew = true;

        node_t n = expr ();

        p.nonew = nonew;

        return arms (pos, n);
    }

    case k_break:
    case k_return:
    {
        uint8_t kind = p.now.kind == k_break ? n_break : n_return;

        step ();

        bool isbare = p.now.kind == k_semi || p.now.kind == k_finish
                      || p.now.kind == k_comma || p.now.kind == k_close;

        return addnode (kind, 0, pos, isbare ? 0 : expr (), 0, 0, 0);
    }

    case k_continue:
        step ();
        return addnode (n_continue, 0, pos, 0, 0, 0, 0);

    case k_dollar:
        step ();
        return addnode (n_splice, 0, pos, name ("a name"), 0, 0, 0);

    case k_name:
    {
        if (isword ("quote") && p.next.kind == k_begin)
        {
            step ();

            node_t n = block ();

            /* A block with one value is only this value.  */
            if (!countof (N (n)->a) && N (n)->b && !N (n)->c)
                n = N (n)->b;

            return addnode (n_quote, 0, pos, n, 0, 0, 0);
        }

        node_t n = path (false);

        if (p.now.kind == k_not && p.next.kind == k_open)
        {
            step ();
            step ();

            return addnode (n_macro, 0, pos, n, values (k_close, "`)`"), 0, 0);
        }

        if (p.now.kind == k_begin && !p.nonew)
        {
            step ();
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
            step ();
            n = addnode (n_call, 0, pos, n, values (k_close, "`)`"), 0, 0);
            break;

        case k_left:
        {
            bool nonew = p.nonew;

            step ();
            p.nonew = false;
            n = addnode (n_index, 0, pos, n, expr (), 0, 0);
            p.nonew = nonew;
            expect (k_right, "`]`");
            break;
        }

        case k_try:
            step ();
            n = addnode (n_try, 0, pos, n, 0, 0, 0);
            break;

        case k_dot:
        {
            step ();
            pos = p.now.pos;

            if (p.now.kind == k_int)
            {
                /* A part of a tuple.  */
                sym_t s = symof (print ("%u", (unsigned)ints.at[p.now.value]));

                step ();
                n = addnode (n_field, 0, pos, n, s, 0, 0);
                break;
            }

            sym_t s = name ("the name of a field");
            list_t args = 0;

            if (p.now.kind == k_path)
            {
                step ();
                expect (k_lt, "`<`");
                args = arguments ();

                if (p.now.kind != k_open)
                    missing ("`(`");
            }

            if (accept (k_open))
            {
                list_t l = values (k_close, "`)`");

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
        step ();
        n = addnode (n_un, o_neg, pos, unary (), 0, 0, 0);
        break;

    case k_not:
        step ();
        n = addnode (n_un, o_not, pos, unary (), 0, 0, 0);
        break;

    case k_mul:
        step ();
        n = addnode (n_deref, 0, pos, unary (), 0, 0, 0);
        break;

    case k_both:
        p.now.kind = k_and;
        p.now.pos++;
        n = addnode (n_ref, 0, pos, unary (), 0, 0, 0);
        break;

    case k_and:
    {
        step ();

        bool ismut = accept (k_mut);

        n = addnode (n_ref, ismut, pos, unary (), 0, 0, 0);
        break;
    }

    default:
        n = postfix (primary ());
    }

    p.depth--;

    return n;
}

/* How strongly each operator binds, from o_add to o_either.  */
static const uint8_t binds[]
    = { 9, 9, 10, 10, 10, 7, 5, 6, 8, 8, 4, 4, 4, 4, 4, 4, 9, 9, 10, 3, 2 };

/* Return an expression whose operators bind at least like LEVEL.  */
static node_t
binary (int level)
{
    node_t n = unary ();

    for (;;)
    {
        uint32_t pos = p.now.pos;

        if (p.now.kind == k_as)
        {
            step ();
            n = addnode (n_cast, 0, pos, n, type (), 0, 0);
            continue;
        }

        if (p.now.kind < k_add || p.now.kind > k_either)
            return n;

        op_t op = (op_t)(p.now.kind - k_add);
        int next = binds[op];

        if (next < level)
            return n;

        step ();

        node_t right = binary (next + 1);

        if (next == 4 && p.now.kind >= k_eq && p.now.kind <= k_ge)
            fail (p.now.pos, "comparisons cannot follow one another; use `&&`");

        n = addnode (n_bin, op, pos, n, right, 0, 0);
    }
}

static node_t
expr (void)
{
    deeper ();

    node_t n = binary (0);
    uint32_t pos = p.now.pos;

    if (p.now.kind == k_to || p.now.kind == k_upto)
    {
        bool isupto = p.now.kind == k_upto;

        step ();
        n = addnode (n_range, isupto, pos, n, binary (0), 0, 0);
    }
    else if (accept (k_set))
        n = addnode (n_set, 0, pos, n, expr (), 0, 0);
    else if (p.now.kind >= k_setadd && p.now.kind <= k_setshr)
    {
        uint8_t op = p.now.kind - k_setadd + 1;

        step ();
        n = addnode (n_set, op, pos, n, expr (), 0, 0);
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

        list_t attrs = attributes (false);
        node_t n = statement (last);

        p.depth--;

        if (!*last)
            return addnode (n_with, 0, pos, attrs, n, 0, 0);

        *last = addnode (n_with, 0, pos, attrs, *last, 0, 0);

        return 0;
    }

    if (accept (k_let))
    {
        node_t x = pattern ();
        node_t t = accept (k_colon) ? type () : 0;
        node_t value = accept (k_set) ? expr () : 0;

        expect (k_semi, "`;`");

        return addnode (n_let, 0, pos, x, t, value, 0);
    }

    /* A statement that ends with a brace is complete: `if a {} *b = 1`.  */
    bool isbrace = p.now.kind == k_begin || p.now.kind == k_if
                   || p.now.kind == k_while || p.now.kind == k_loop
                   || p.now.kind == k_for || p.now.kind == k_match;
    node_t n = isbrace && p.now.kind != k_begin ? primary ()
               : isbrace                        ? block ()
                                                : expr ();

    if (isbrace && p.now.kind == k_dot)
        n = postfix (n);

    if (p.now.kind == k_finish)
        *last = n;
    else if (!accept (k_semi) && !isclosed (n))
        missing ("`;`");

    return addnode (n_do, 0, pos, n, 0, 0, 0);
}

static node_t
block (void)
{
    uint32_t pos = p.now.pos, start = p.stack.n;
    bool nonew = p.nonew;
    node_t last = 0;

    deeper ();
    expect (k_begin, "`{`");
    p.nonew = false;

    list_t attrs = attributes (true);

    while (p.now.kind != k_finish && !last)
    {
        if (accept (k_semi))
            continue;

        node_t n = statement (&last);

        if (!last)
            push (&p.stack, n);
    }

    uint32_t end = p.now.pos;

    expect (k_finish, "`}`");
    p.nonew = nonew;
    p.depth--;

    return addnode (n_block, 0, pos, since (start), last, attrs, end);
}

/* Items.  */

/* Return the attributes here: `#[...]`, or `#![...]` for inner ones.  */
static list_t
attributes (bool isinner)
{
    uint32_t start = p.stack.n;

    while (p.now.kind == k_hash && (p.next.kind == k_not) == isinner)
    {
        step ();

        if (isinner)
            step ();

        expect (k_left, "`[`");

        do
        {
            uint32_t pos = p.now.pos;

            /* Some names are words, such as `extern`.  */
            sym_t s
                = intern (p.base + (p.now.pos - p.pos), p.now.end - p.now.pos);

            if (p.now.kind != k_name
                && (p.now.kind < k_as || p.now.kind > k_while))
                missing ("the name of an attribute");

            step ();

            list_t args = accept (k_open) ? values (k_close, "`)`") : 0;

            push (&p.stack, addnode (n_attr, 0, pos, s, args, 0, 0));
        } while (accept (k_comma));

        expect (k_right, "`]`");
    }

    return since (start);
}

/* Return the parameters in <>, if there are any.  */
static list_t
generics (void)
{
    uint32_t start = p.stack.n;

    if (!accept (k_lt))
        return 0;

    while (p.now.kind != k_gt)
    {
        uint32_t pos = p.now.pos, inner = p.stack.n;
        sym_t s = name ("the name of a parameter");
        list_t bounds = 0;
        node_t of = 0;

        if (accept (k_colon))
        {
            node_t first = type ();

            /* Native types are not traits, so `N: usize` is a number.  */
            if (N (first)->kind == n_name && !N (first)->c
                && typeby (N (first)->a))
                of = first;
            else
            {
                push (&p.stack, first);

                while (accept (k_add))
                {
                    first = type ();
                    push (&p.stack, first);
                }

                bounds = since (inner);
            }
        }

        push (&p.stack, addnode (n_generic, 0, pos, s, bounds, of, 0));

        if (!accept (k_comma))
            break;
    }

    closeangle ();

    return since (start);
}

/* Return `self`, `&self` or `&mut self`, or 0 if there is none.  */
static node_t
selfparam (void)
{
    uint32_t pos = p.now.pos;
    bool isref = p.now.kind == k_and, ismut = false;

    if (isref && p.next.kind == k_mut)
    {
        /* `&mut` always is `&mut self` before a name without a colon, which
           no other parameter begins with.  */
        step ();
        step ();
        ismut = true;
    }
    else if (isref && p.next.kind == k_name)
        step ();
    else if (p.now.kind == k_mut && p.next.kind == k_name
             && !strcmp (textof (p.next.value), "self"))
    {
        step ();
        ismut = true;
    }

    if (!isword ("self"))
    {
        if (isref)
            missing ("`self`");

        return 0;
    }

    sym_t s = name ("`self`");
    node_t t;

    if (!isref && accept (k_colon))
        t = type ();
    else
        t = addnode (n_name, 0, pos, symof ("Self"), 0, 0, 0);

    if (isref)
        t = addnode (n_ref, ismut, pos, t, 0, 0, 0);

    return addnode (n_param, !isref && ismut, pos, s, t, 0, 0);
}

/* Return the function behind `fn` or `macro`.  */
static node_t
function (bool isconst, bool ismacro)
{
    uint32_t pos = p.now.pos, start = p.stack.n;
    sym_t s = name ("the name of a function");
    list_t params = generics ();

    expect (k_open, "`(`");

    while (p.now.kind != k_close)
    {
        node_t n = p.stack.n == start ? selfparam () : 0;

        if (!n)
        {
            uint32_t at = p.now.pos;
            bool ismut = accept (k_mut);
            sym_t what = name ("the name of a parameter");

            expect (k_colon, "`:`");
            n = addnode (n_param, ismut, at, what, type (), 0, 0);
        }

        push (&p.stack, n);

        if (!accept (k_comma))
            break;
    }

    expect (k_close, "`)`");

    list_t l = since (start);
    uint32_t rest[2] = { accept (k_arrow) ? type () : 0, 0 };

    if (!accept (k_semi))
        rest[1] = block ();

    node_t n = addnode (n_fn, 0, pos, s, params, l, listof (rest, 2));

    N (n)->isconst = isconst || ismacro;
    N (n)->ismacro = ismacro;

    return n;
}

/* Return the members up to END, which have names or are a tuple.  */
static list_t
members (bool isnamed)
{
    uint32_t start = p.stack.n;
    uint8_t end = isnamed ? k_finish : k_close;

    while (p.now.kind != end)
    {
        uint32_t pos = p.now.pos;
        bool ispub = accept (k_pub);
        sym_t s = symof (print ("%u", p.stack.n - start));

        if (isnamed)
        {
            s = name ("the name of a field");
            expect (k_colon, "`:`");
        }

        push (&p.stack, addnode (n_member, ispub, pos, s, type (), 0, 0));

        if (!accept (k_comma))
            break;
    }

    expect (end, isnamed ? "`}`" : "`)`");

    return since (start);
}

/* Return items up to `}`.  */
static list_t
items (bool isinner)
{
    uint32_t start = p.stack.n;

    expect (k_begin, "`{`");

    while (p.now.kind != k_finish)
    {
        node_t n = item (isinner);

        push (&p.stack, n);
    }

    step ();

    return since (start);
}

/* Return what follows `use`, with all names in braces.  */
static node_t
import (node_t before)
{
    uint32_t pos = p.now.pos, start = p.stack.n;

    if (accept (k_begin))
    {
        while (p.now.kind != k_finish)
        {
            node_t n = import (before);

            push (&p.stack, n);

            if (!accept (k_comma))
                break;
        }

        expect (k_finish, "`}`");

        return addnode (n_mod, 0, pos, 0, since (start), 0, 0);
    }

    node_t n = addnode (n_name, 0, pos, name ("a name"), 0, before, 0);

    if (accept (k_path))
        return import (n);

    sym_t s = accept (k_as) ? name ("a name") : N (n)->a;

    return addnode (n_use, 0, pos, n, s, 0, 0);
}

/* Return an item.  In an impl or a trait there are only functions.  */
static node_t
item (bool isinner)
{
    list_t attrs = attributes (false);
    bool ispub = accept (k_pub), isconst = false;
    uint32_t pos = p.now.pos, start = p.stack.n;
    uint8_t kind = p.now.kind;
    node_t n = 0;

    if (kind == k_const && p.next.kind == k_fn)
    {
        step ();
        isconst = true;
        kind = k_fn;
    }

    if (isinner && kind != k_fn)
        missing ("`fn`");

    if (kind >= k_as && kind <= k_while)
        step ();

    switch (kind)
    {
    case k_fn:
        n = function (isconst, false);
        break;

    case k_macro:
        n = function (true, true);
        break;

    case k_struct:
    {
        sym_t s = name ("the name of a struct");
        list_t params = generics (), l = 0;

        if (accept (k_begin))
            l = members (true);
        else
        {
            if (accept (k_open))
                l = members (false);

            expect (k_semi, "`;`");
        }

        n = addnode (n_struct, 0, pos, s, params, l, 0);
        break;
    }

    case k_enum:
    {
        sym_t s = name ("the name of an enum");
        list_t params = generics ();

        expect (k_begin, "`{`");

        while (p.now.kind != k_finish)
        {
            uint32_t at = p.now.pos;
            sym_t what = name ("the name of a variant");
            bool isnamed = p.now.kind == k_begin;
            list_t l = 0;
            node_t number = 0;

            if (accept (k_begin) || accept (k_open))
                l = members (isnamed);
            else if (accept (k_set))
                number = expr ();

            push (&p.stack,
                  addnode (n_variant, isnamed, at, what, l, number, 0));

            if (!accept (k_comma))
                break;
        }

        expect (k_finish, "`}`");
        n = addnode (n_enum, 0, pos, s, params, since (start), 0);
        break;
    }

    case k_impl:
    {
        node_t t = type (), trait = 0;

        if (accept (k_for))
        {
            trait = t;
            t = type ();
        }

        n = addnode (n_impl, 0, pos, t, trait, items (true), 0);
        break;
    }

    case k_trait:
    {
        sym_t s = name ("the name of a trait");

        n = addnode (n_trait, 0, pos, s, 0, items (true), 0);
        break;
    }

    case k_type:
    {
        sym_t s = name ("the name of a type");
        list_t params = generics ();

        expect (k_set, "`=`");

        node_t t = type (), cond = accept (k_where) ? expr () : 0;

        expect (k_semi, "`;`");
        n = addnode (n_type, 0, pos, s, params, t, cond);
        break;
    }

    case k_const:
    case k_static:
    {
        sym_t s = name ("the name of a constant");

        expect (k_colon, "`:`");

        node_t t = type ();

        expect (k_set, "`=`");
        n = addnode (kind == k_const ? n_const : n_static, 0, pos, s, t,
                     expr (), 0);
        expect (k_semi, "`;`");
        break;
    }

    case k_use:
        n = import (0);
        expect (k_semi, "`;`");
        break;

    case k_mod:
    {
        sym_t s = name ("the name of a module");

        n = addnode (n_mod, 0, pos, s, items (false), 0, 0);
        break;
    }

    case k_extern:
        if (p.now.kind == k_text && strcmp (textof (p.now.value), "C"))
            fail (p.now.pos, "the only other language is \"C\"");

        expect (k_text, "`\"C\"`");
        n = addnode (n_extern, 0, pos, items (true), 0, 0, 0);
        break;

    default:
        missing ("an item, such as `fn` or `struct`");
    }

    N (n)->ispub = ispub;
    N (n)->extra = attrs;

    return n;
}

list_t
parse (uint32_t f, list_t *attrs)
{
    const file_t *file = files.at + f;

    p.cursor = p.base = file->text;
    p.pos = file->base;
    p.stack.n = 0;
    p.depth = 0;
    p.nonew = false;
    step ();
    step ();
    *attrs = attributes (true);

    while (p.now.kind != k_end)
    {
        node_t n = item (false);

        push (&p.stack, n);
    }

    return since (0);
}

/* Copies.  */

node_t
copytree (node_t n, uint32_t mark, node_t (*splice) (sym_t, void *), void *data)
{
    if (!n)
        return 0;

    tree_t t = *N (n);
    uint32_t *fields[] = { &t.a, &t.b, &t.c, &t.d };

    if (t.kind == n_splice)
        return copytree (splice (t.a, data), 0, splice, data);

    /* Names that come from an argument already know where they are from.  */
    if (mark && (t.kind == n_name || t.kind == n_bind))
        t.extra = mark;

    for (int i = 0; i < 4; i++)
    {
        char shape = shapes[t.kind][i];

        if (shape == 'n')
            *fields[i] = copytree (*fields[i], mark, splice, data);
        else if (shape == 'l' && *fields[i])
        {
            nums_t copy = { 0 };

            each (x, *fields[i]) push (&copy, copytree (x, mark, splice, data));

            *fields[i] = listof (copy.at, copy.n);
            __builtin_free (copy.at);
        }
    }

    nodes.at[nodes.n] = t;

    return nodes.n++;
}
