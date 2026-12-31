/* parse.c - Items, and what the parts of the parser share.

   Part of the LEM project, under the MIT License.
   SPDX-License-Identifier: MIT

   The parser never needs more than two tokens.  The first error ends the file,
   so that nothing is guessed.  */

#include "front/parse.h"
#include <string.h>

struct parser p;

/* Return a list of the parts since START, and forget them.  */
list_t
since (uint32_t start)
{
    list_t l = listof (p.stack.at + start, p.stack.n - start);

    p.stack.n = start;

    return l;
}

/* Move to the next token.  */
void
nexttoken (void)
{
    p.last = p.now.end;
    p.now = p.next;
    p.next = lex (&p.cursor, p.base, p.pos);
}

/* Return the text of the token T.  */
const char *
tokentext (tok_t t)
{
    if (t.kind == k_end)
        return "the end of the file";

    return print ("`%.*s`", (int)(t.end - t.pos), p.base + (t.pos - p.pos));
}

/* Fail because WANT is missing.  */
void
missing (const char *want)
{
    if (p.now.kind == k_bad)
        fail (p.now.pos, "this is not a token of LEM");

    fail (p.now.pos, "expected %s before %s", want, tokentext (p.now));
}

/* Return whether the token is KIND, and pass it if it is.  */
bool
accept (uint8_t kind)
{
    if (p.now.kind != kind)
        return false;

    nexttoken ();

    return true;
}

/* Pass a token of KIND, which is written as WANT.  */
void
expect (uint8_t kind, const char *want)
{
    if (!accept (kind))
        missing (want);
}

/* Pass the `$x` or `${ x }` here, and return the tree of x.  */
static node_t
readsplice (void)
{
    uint32_t pos = p.now.pos;

    if (!p.isquote)
        fail (pos, "`$` only is in a quotation of a macro");

    nexttoken ();

    if (p.now.kind == k_begin)
    {
        /* This runs in the macro, and is not quoted.  */
        p.isquote = false;

        node_t n = readblock ();

        p.isquote = true;

        return n;
    }

    if (p.now.kind != k_name)
        missing ("a name or `{` behind `$`");

    node_t n = addnode (n_name, 0, p.now.pos, p.now.value, 0, 0, 0);

    nexttoken ();

    return n;
}

/* Pass a name and return it.  WHAT tells what it is for.  */
sym_t
readname (const char *what)
{
    sym_t s = p.now.value;

    if (p.now.kind == k_dollar)
        return splicedname (readsplice ());

    if (p.now.kind != k_name)
        missing (what);

    nexttoken ();

    return s;
}

node_t
splice (void)
{
    uint32_t pos = p.now.pos;

    return addnode (n_splice, 0, pos, readsplice (), 0, 0, 0);
}

/* Return whether the token is a name with this TEXT.  */
bool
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

/* Go one level deeper.  */
void
deeper (void)
{
    if (++p.depth > mostdepth)
        fail (p.now.pos, "this is nested too deeply");
}

bool
readseq (node_t (*read) (void), uint8_t end, const char *want)
{
    bool iscomma = false;

    while (p.now.kind != end)
    {
        node_t n = read ();

        push (&p.stack, n);
        iscomma = accept (k_comma);

        if (!iscomma)
            break;
    }

    expect (end, want);

    return iscomma;
}

node_t
readref (node_t (*of) (void))
{
    uint32_t pos = p.now.pos;
    bool ismut = false;

    /* `&&` is two references.  */
    if (p.now.kind == k_both)
    {
        p.now.kind = k_and;
        p.now.pos++;
    }
    else
    {
        nexttoken ();
        ismut = accept (k_mut);
    }

    return addnode (n_ref, ismut, pos, of (), 0, 0, 0);
}

/* Return the arguments up to `>`: types, or numbers.  */
list_t
readargs_ (void)
{
    uint32_t start = p.stack.n;

    while (p.now.kind != k_gt && p.now.kind != k_shr)
    {
        node_t n;

        if (p.now.kind == k_begin)
            n = readblock ();
        else if (p.now.kind == k_int || p.now.kind == k_true
                 || p.now.kind == k_false)
            n = readliteral ();
        else if (p.now.kind == k_name && p.next.kind == k_set)
        {
            /* What a type of the trait has to be: `Iter<Item = u32>`.  */
            uint32_t pos = p.now.pos;
            sym_t s = readname ("a name");

            nexttoken ();
            n = addnode (n_init, 0, pos, s, readtype (), 0, 0);
        }
        else
            n = readtype ();

        push (&p.stack, n);

        if (!accept (k_comma))
            break;
    }

    closeangle ();

    return since (start);
}

/* Return a path.  In an expression, arguments need `::` before them.  */
node_t
readpath (bool istype)
{
    node_t n = 0;

    do
    {
        uint32_t pos = p.now.pos;
        bool isalone = p.now.kind == k_dollar && !n;
        sym_t s = readname ("a name");
        list_t args = 0;

        /* Any tree can stand before `::`, such as a type.  */
        if (isalone && p.now.kind != k_lt
            && (p.now.kind != k_path || p.next.kind != k_lt))
        {
            n = addnode (n_splice, 0, pos, s & ~(1u << 31), 0, 0, 0);
            continue;
        }

        if (isalone && !istype && p.now.kind == k_lt)
        {
            n = addnode (n_splice, 0, pos, s & ~(1u << 31), 0, 0, 0);
            break;
        }

        if (istype && accept (k_lt))
            args = readargs_ ();
        else if (p.now.kind == k_path && p.next.kind == k_lt)
        {
            nexttoken ();
            nexttoken ();
            args = readargs_ ();
        }

        n = addnode (n_name, 0, pos, s, args, n, 0);
    } while (accept (k_path));

    return n;
}

/* Items.  */

/* Return the attributes here: `#[...]`, or `#![...]` for inner ones.  */
list_t
readattrs (bool isinner)
{
    uint32_t start = p.stack.n;
    bool isoff = false;

    while (p.now.kind == k_hash && (p.next.kind == k_not) == isinner)
    {
        nexttoken ();

        if (isinner)
            nexttoken ();

        expect (k_left, "`[`");

        do
        {
            uint32_t pos = p.now.pos;

            /* Some names are words, such as `extern`.  */
            sym_t s
                = intern (p.base + (p.now.pos - p.pos), p.now.end - p.now.pos);

            if (p.now.kind != k_name
                && (p.now.kind < k_as || p.now.kind > k_yield))
                missing ("the name of an attribute");

            nexttoken ();

            list_t args = accept (k_open) ? readvalues (k_close, "`)`") : 0;

            if (!strcmp (textof (s), "when"))
            {
                if (countof (args) != 1)
                    fail (pos, "write `when(condition)`");

                isoff |= !isgiven (itemof (args, 0));
                continue;
            }

            push (&p.stack, addnode (n_attr, 0, pos, s, args, 0, 0));
        } while (accept (k_comma));

        expect (k_right, "`]`");
    }

    p.isoff = isoff;

    return since (start);
}

list_t
readbounds (node_t first)
{
    uint32_t start = p.stack.n;

    first = first ? first : readtype ();
    push (&p.stack, first);

    while (accept (k_add))
    {
        first = readtype ();
        push (&p.stack, first);
    }

    return since (start);
}

/* Return what is behind `where`.  The bounds of the names in PARAMS go to
   these.  */
static list_t
readwhere (list_t params)
{
    uint32_t start = p.stack.n;

    if (!accept (k_where))
        return 0;

    while (p.now.kind != k_begin && p.now.kind != k_semi)
    {
        uint32_t pos = p.now.pos;
        node_t t = readtype (), own = 0;

        expect (k_colon, "`:`");

        list_t bounds = readbounds (0);

        if (isident (t))
            each (g, params)
                if (N (g)->a == N (t)->a)
                    own = g;

        if (own)
            N (own)->b = concat (N (own)->b, bounds);
        else
            push (&p.stack, addnode (n_where, 0, pos, t, bounds, 0, 0));

        if (!accept (k_comma))
            break;
    }

    return since (start);
}

/* Return the parameters in <>, if there are any.  */
static list_t
readgenerics (void)
{
    uint32_t start = p.stack.n;

    if (!accept (k_lt))
        return 0;

    while (p.now.kind != k_gt)
    {
        uint32_t pos = p.now.pos;
        sym_t s = readname ("the name of a parameter");
        list_t bounds = 0;
        node_t of = 0;

        if (accept (k_colon))
        {
            node_t first = readtype ();

            /* Native types are not traits, so `N: usize` is a number.  */
            if (N (first)->kind == n_name && !N (first)->c
                && typeby (N (first)->a))
                of = first;
            else
                bounds = readbounds (first);
        }

        push (&p.stack, addnode (n_generic, 0, pos, s, bounds, of, 0));

        if (!accept (k_comma))
            break;
    }

    closeangle ();

    return differing (since (start));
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
        nexttoken ();
        nexttoken ();
        ismut = true;
    }
    else if (isref && p.next.kind == k_name)
        nexttoken ();
    else if (p.now.kind == k_mut && p.next.kind == k_name
             && !strcmp (textof (p.next.value), "self"))
    {
        nexttoken ();
        ismut = true;
    }

    if (!isword ("self"))
    {
        if (isref)
            missing ("`self`");

        return 0;
    }

    sym_t s = readname ("`self`");
    node_t t;

    if (!isref && accept (k_colon))
        t = readtype ();
    else
        t = addnode (n_name, 0, pos, symof ("Self"), 0, 0, 0);

    if (isref)
        t = addnode (n_ref, ismut, pos, t, 0, 0, 0);

    return addnode (n_param, !isref && ismut, pos, s, t, 0, 0);
}

/* Return a parameter whose place takes the pattern here.  The function gets a
   `let` for this pattern in front of its body, which is added to LETS.  */
static node_t
patternparam (nums_t *lets)
{
    uint32_t pos = p.now.pos;
    node_t pattern = wholepattern ();
    sym_t s = symof (print ("{%u}", lets->n));

    expect (k_colon, "`:`");

    node_t t = readtype ();

    push (lets, addnode (n_let, 0, pos, pattern, 0,
                         addnode (n_name, 0, pos, s, 0, 0, 0), 0));

    return addnode (n_param, 0, pos, s, t, 0, 0);
}

/* Return the body of a function, which can wait until somebody needs it.  */
static node_t
readbody (void)
{
    uint32_t pos = p.now.pos;
    const char *end = p.islate && !p.isquote && p.now.kind == k_begin
                          ? skipblock (p.base + (pos - p.pos))
                          : NULL;

    if (!end)
        return readblock ();

    p.cursor = end;
    nexttoken ();
    nexttoken ();
    p.last = p.pos + (uint32_t)(end - p.base);

    return addnode (n_late, 0, pos, 0, 0, 0, 0);
}

/* Return the function behind `fn` or `macro`.  */
static node_t
function (bool isconst, bool ismacro)
{
    uint32_t pos = p.now.pos, start = p.stack.n;
    sym_t s = readname ("the name of a function");
    list_t params = readgenerics ();

    expect (k_open, "`(`");

    bool isopen = false;
    nums_t lets = { 0 };

    while (p.now.kind != k_close)
    {
        /* A function of C can take more than it names.  */
        if (accept (k_more))
        {
            isopen = true;
            break;
        }

        node_t n
            = p.stack.n == start && p.now.kind != k_dollar ? selfparam () : 0;

        bool isname = p.now.kind == k_mut || p.now.kind == k_dollar
                      || (p.now.kind == k_name && p.next.kind != k_path
                          && p.next.kind != k_open && p.next.kind != k_begin
                          && p.next.kind != k_at);

        if (!n && !isname)
            n = patternparam (&lets);
        else if (!n)
        {
            uint32_t at = p.now.pos;
            bool ismut = accept (k_mut);
            sym_t what = readname ("the name of a parameter");

            expect (k_colon, "`:`");
            n = addnode (n_param, ismut, at, what, readtype (), 0, 0);
        }

        push (&p.stack, n);

        if (!accept (k_comma))
            break;
    }

    expect (k_close, "`)`");

    list_t l = differing (since (start));
    uint32_t rest[3] = { accept (k_arrow) ? readtype () : 0, 0, 0 };

    rest[2] = readwhere (params);

    if (!accept (k_semi))
        rest[1] = lets.n ? readblock () : readbody ();

    if (lets.n && !rest[1])
        fail (pos, "a parameter with a pattern needs a body");

    if (lets.n)
        N (rest[1])->a = concat (listof (lets.at, lets.n), N (rest[1])->a);

    vecdrop (&lets);

    node_t n = addnode (n_fn, isopen, pos, s, params, l, listof (rest, 3));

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
        list_t attrs = readattrs (false);
        bool isoff = p.isoff;
        uint32_t pos = p.now.pos;
        bool ispub = accept (k_pub);
        sym_t s = symof (print ("%u", p.stack.n - start));

        if (isnamed)
        {
            s = readname ("the name of a field");
            expect (k_colon, "`:`");
        }

        node_t n = addnode (n_member, ispub, pos, s, readtype (), attrs, 0);

        if (!isoff)
            push (&p.stack, n);

        if (!accept (k_comma))
            break;
    }

    expect (end, isnamed ? "`}`" : "`)`");

    return since (start);
}

/* Return items up to `}`.  */
static list_t
items (uint8_t only)
{
    uint32_t start = p.stack.n;

    expect (k_begin, "`{`");

    while (p.now.kind != k_finish)
    {
        node_t n = readitem (only);

        if (n)
            push (&p.stack, n);
    }

    nexttoken ();

    return since (start);
}

/* Return the names that follow BEFORE in a `use`: one, or a module without a
   name for those in braces.  Each gets ISPUB and ATTRS.  */
static node_t
import (node_t before, bool ispub, list_t attrs)
{
    uint32_t pos = p.now.pos, start = p.stack.n;
    node_t n;

    if (accept (k_begin))
    {
        while (p.now.kind != k_finish)
        {
            n = import (before, ispub, attrs);
            push (&p.stack, n);

            if (!accept (k_comma))
                break;
        }

        expect (k_finish, "`}`");

        return addnode (n_mod, 0, pos, 0, since (start), 0, 0);
    }

    if (p.now.kind == k_mul)
        fail (pos, "a `use` names each item, so `*` cannot stand here");

    sym_t name = readname ("a name");

    /* In braces, `self` is the module before them.  */
    if (before && name == symof ("self"))
    {
        n = before;
        name = N (n)->a;
    }
    else
    {
        n = addnode (n_name, 0, pos, name, 0, before, 0);

        if (accept (k_path))
            return import (n, ispub, attrs);
    }

    if (accept (k_as))
        name = readname ("a name");

    n = addnode (n_use, 0, pos, n, name, 0, 0);
    N (n)->ispub = ispub;
    N (n)->attrs = attrs;

    return n;
}

bool
isitem (void)
{
    switch (p.now.kind)
    {
    case k_fn:
    case k_struct:
    case k_enum:
    case k_impl:
    case k_trait:
    case k_const:
    case k_static:
    case k_type:
    case k_use:
    case k_macro:
    case k_extern:
        return true;
    }

    return false;
}

node_t
readitem (uint8_t only)
{
    return itemwith (readattrs (false), only);
}

node_t
itemwith (list_t attrs, uint8_t only)
{
    bool isoff = p.isoff, ispub = accept (k_pub), isconst = false;
    uint32_t pos = p.now.pos, start = p.stack.n;
    uint8_t kind = p.now.kind;
    node_t n = 0;

    if (kind == k_dollar || (kind == k_name && !only))
    {
        /* What a macro makes, or what a quotation inserts.  */
        if (countof (attrs) || ispub)
            fail (pos, "an attribute or `pub` belongs before an item");

        n = kind == k_dollar && p.isquote ? splice () : readpath (false);

        if (N (n)->kind != n_splice || p.now.kind == k_not)
        {
            if (p.now.kind != k_not)
                fail (pos,
                      "expected an item, such as `fn` or `struct`, before "
                      "`%s`",
                      textof (N (n)->a));

            nexttoken ();
            expect (k_open, "`(`");
            n = addnode (n_macro, 0, pos, n, readtrees (), 0, 0);
            expect (k_semi, "`;`");
        }
        else
            accept (k_semi);

        return isoff ? 0 : n;
    }

    if (kind == k_const && p.next.kind == k_fn)
    {
        nexttoken ();
        isconst = true;
        kind = k_fn;
    }

    bool istype = only == k_impl && kind == k_type;
    bool isconstant = only == k_impl && kind == k_const;

    if (only && kind != k_fn && kind != only && !istype && !isconstant)
        missing ("`fn`");

    if (kind >= k_as && kind <= k_yield)
        nexttoken ();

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
        sym_t s = readname ("the name of a struct");
        list_t params = readgenerics (), l = 0;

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
        sym_t s = readname ("the name of an enum");
        list_t params = readgenerics ();

        expect (k_begin, "`{`");

        while (p.now.kind != k_finish)
        {
            list_t attrs = readattrs (false);
            bool isoff = p.isoff;
            uint32_t at = p.now.pos;
            sym_t what = readname ("the name of a variant");
            bool isnamed = p.now.kind == k_begin;
            list_t l = 0;
            node_t number = 0;

            if (accept (k_begin) || accept (k_open))
                l = members (isnamed);
            else if (accept (k_set))
                number = readexpr ();

            node_t x = addnode (n_variant, isnamed, at, what, l, number, attrs);

            if (!isoff)
                push (&p.stack, x);

            if (!accept (k_comma))
                break;
        }

        expect (k_finish, "`}`");
        n = addnode (n_enum, 0, pos, s, params, since (start), 0);
        break;
    }

    case k_impl:
    {
        node_t t = readtype (), trait = 0;

        if (accept (k_for))
        {
            trait = t;
            t = readtype ();
        }

        list_t where = readwhere (0);

        n = addnode (n_impl, 0, pos, t, trait, items (k_impl), where);
        break;
    }

    case k_trait:
    {
        sym_t s = readname ("the name of a trait");

        list_t params = readgenerics ();
        list_t supers = accept (k_colon) ? readbounds (0) : 0;

        n = addnode (n_trait, 0, pos, s, params, differing (items (k_impl)),
                     supers);
        break;
    }

    case k_type:
    {
        sym_t s = readname ("the name of a type");

        if (istype && (p.now.kind == k_colon || p.now.kind == k_semi))
        {
            /* A trait only says what the type can do.  */
            list_t bounds = accept (k_colon) ? readbounds (0) : 0;

            expect (k_semi, "`;`");
            n = addnode (n_type, 1, pos, s, bounds, 0, 0);
            break;
        }

        list_t params = istype ? 0 : readgenerics ();

        expect (k_set, "`=`");

        node_t t = readtype (), cond = accept (k_where) ? readexpr () : 0;

        expect (k_semi, "`;`");
        n = addnode (n_type, 0, pos, s, params, t, cond);
        break;
    }

    case k_const:
    case k_static:
    {
        sym_t s = readname ("the name of a constant");

        expect (k_colon, "`:`");

        node_t t = readtype ();

        /* One of another language has its value there, and one of a trait can
           leave it to the impls.  */
        bool isbare = (kind == only || isconstant) && p.now.kind == k_semi;

        if (!isbare)
            expect (k_set, "`=`");

        n = addnode (kind == k_const ? n_const : n_static, 0, pos, s, t,
                     isbare ? 0 : readexpr (), 0);
        expect (k_semi, "`;`");
        break;
    }

    case k_use:
        n = import (0, ispub, attrs);
        expect (k_semi, "`;`");
        break;

    case k_mod:
    {
        sym_t s = readname ("the name of a module");

        n = addnode (n_mod, 0, pos, s, items (0), 0, 0);
        break;
    }

    case k_extern:
        if (p.now.kind == k_text && strcmp (textof (p.now.value), "C"))
            fail (p.now.pos, "the only other language is \"C\"");

        expect (k_text, "`\"C\"`");
        n = addnode (n_extern, 0, pos, items (k_static), 0, 0, 0);
        break;

    default:
        missing ("an item, such as `fn` or `struct`");
    }

    N (n)->ispub = ispub;
    N (n)->attrs = attrs;

    return isoff ? 0 : n;
}

/* Begin to read the file F from the position POS on.  */
static void
start (const file_t *f, uint32_t pos)
{
    p.base = f->text;
    p.pos = f->base;
    p.cursor = p.base + (pos - p.pos);
    p.stack.n = 0;
    p.depth = 0;
    p.nonew = p.isquote = p.isasm = false;
    nexttoken ();
    nexttoken ();
}

void
readlate (node_t n)
{
    uint32_t line, column, pos = N (n)->pos;

    if (N (n)->kind != n_late)
        return;

    start (fileat (pos, &line, &column), pos);

    /* Who has the number of the tree finds the block there.  */
    const tree_t *x = N (readblock ());

    N (n)->kind = n_block;
    N (n)->op = x->op;
    N (n)->a = x->a;
    N (n)->b = x->b;
    N (n)->c = x->c;
    N (n)->d = x->d;
}

list_t
parse (uint32_t f, list_t *attrs, bool islate)
{
    p.islate = islate;
    start (files.at + f, files.at[f].base);
    *attrs = readattrs (true);

    bool isoff = p.isoff;

    while (p.now.kind != k_end)
    {
        node_t n = readitem (0);

        if (n)
            push (&p.stack, n);
    }

    if (isoff)
        p.stack.n = 0;

    return since (0);
}
