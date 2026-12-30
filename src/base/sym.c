/* sym.c - Short names for the linker.

   Part of the LEM project, under the MIT License.
   SPDX-License-Identifier: MIT

   A symbol is `_L`, then `_` and a letter if it is no function, and then the
   name in LEM in two steps:

   1. Each part of the name gets a letter: `u32` is `m`, `&mut ` is `Q`, and any
      word its length and itself.  Nothing stands for `::` between two words,
      and `E` closes all kinds of brackets.
   2. What was there before is not written again: `B` and two digits say where
      it is and how long.

   Both can be undone, and there is no hash, so two names never get one symbol,
   and a symbol only depends on its name.  doc/how/sym.md has the letters.
   */

#include "base/base.h"
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Words of the language.  */
static const struct
{
    const char *text;
    char letter;
} words[] = {
    { "i8", 'a' },    { "bool", 'b' },  { "atomic", 'c' }, { "f64", 'd' },
    { "str", 'e' },   { "f32", 'f' },   { "gen", 'g' },    { "u8", 'h' },
    { "isize", 'i' }, { "usize", 'j' }, { "f16", 'k' },    { "i32", 'l' },
    { "u32", 'm' },   { "i128", 'n' },  { "u128", 'o' },   { "f80", 'p' },
    { "f128", 'q' },  { "range", 'r' }, { "i16", 's' },    { "u16", 't' },
    { "Expr", 'v' },  { "i64", 'x' },   { "u64", 'y' },    { "never", 'z' },
};

/* All other parts, the longer ones first.  */
static const struct
{
    const char *text;
    char letter, close;
} marks[] = {
    { "checked ", 'H', 0 }, { "next of ", 'L', 0 }, { "*const ", 'P', 0 },
    { "drop ", 'J', 0 },    { "&mut ", 'Q', 0 },    { "*mut ", 'O', 0 },
    { "dyn ", 'D', 0 },     { " -> ", 'Y', 0 },     { " of ", 'G', 0 },
    { " as ", 'U', 0 },     { "fn(", 'F', ')' },    { ", ", '_', 0 },
    { "::", 'N', 0 },       { "&", 'R', 0 },        { "<", 'I', '>' },
    { "[", 'S', ']' },      { "(", 'T', ')' },      { "{", 'K', '}' },
    { "/", 'M', 0 },
};

#define countin(x) (sizeof (x) / sizeof *(x))

/* What stands before the next part.  */
enum before
{
    b_none,
    b_word, /* `::` belongs between this and a word.  */
    b_number
};

typedef vec (char) chars_t;

/* Where a name is read or written: the brackets that are open, and what comes
   before.  */
struct walk
{
    chars_t open;
    uint8_t before;
};

static void
addtext (chars_t *to, const char *text, size_t n)
{
    for (size_t i = 0; i < n; i++)
        push (to, text[i]);
}

static bool
isword (char c)
{
    return isalnum ((unsigned char)c) || c == '_';
}

/* Return how many digits TEXT begins with if they are a number, or 0.  */
static size_t
numberat (const char *text)
{
    size_t n = strspn (text, "0123456789");

    return !n || isword (text[n]) || (*text == '0' && n > 1) ? 0 : n;
}

/* Write the first part of TEXT to TO, and return its length.  */
static size_t
putpart (chars_t *to, struct walk *w, const char *text)
{
    static const char hex[] = "0123456789abcdef";
    size_t n = 0, digits;

    if (!strncmp (text, "::", 2) && w->before == b_word && isword (text[2])
        && !numberat (text + 2))
        text += 2, n = 2;
    else if (w->before == b_word && isword (*text))
        goto odd;

    if (!strncmp (text, "()", 2))
    {
        push (to, 'u');
        w->before = b_word;

        return 2;
    }

    if (!strncmp (text, "; ", 2) && (digits = numberat (text + 2)))
    {
        push (to, 'A');
        addtext (to, text + 2, digits);
        w->before = b_number;

        return digits + 2;
    }

    bool isless = *text == '-' && numberat (text + 1);

    if ((digits = numberat (text + isless)))
    {
        push (to, isless ? 'W' : 'V');
        addtext (to, text + isless, digits);
        w->before = b_number;

        return digits + isless;
    }

    /* A word behind `::` is only a word.  */
    for (size_t i = 0; !n && i < countin (marks); i++)
    {
        size_t size = strlen (marks[i].text);

        if (strncmp (text, marks[i].text, size))
            continue;

        push (to, marks[i].letter);

        if (marks[i].close)
            push (&w->open, marks[i].close);

        w->before = b_none;

        return size;
    }

    if (w->open.n && *text == w->open.at[w->open.n - 1])
    {
        push (to, 'E');
        w->open.n--;
        w->before = b_word;

        return 1;
    }

    if (isword (*text))
    {
        size_t size = 0;

        while (isword (text[size]))
            size++;

        w->before = b_word;

        for (size_t i = 0; i < countin (words); i++)
            if (strlen (words[i].text) == size
                && !memcmp (words[i].text, text, size))
            {
                push (to, words[i].letter);

                return n + size;
            }

        char length[24];

        addtext (to, length, snprintf (length, sizeof length, "%zu", size));

        /* The length ends here.  */
        if (*text == '_' || isdigit ((unsigned char)*text))
            push (to, '_');

        addtext (to, text, size);

        return n + size;
    }

odd:
    /* Anything else, such as a letter of another language.  */
    push (to, 'X');
    push (to, hex[(unsigned char)*text >> 4]);
    push (to, hex[*text & 15]);
    w->before = b_none;

    return 1;
}

/* Digits of what is there already.  */
static const char base[]
    = "0123456789abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ";

#define least 4  /* What is shorter is written again.  */
#define near 62  /* Places that `B` can name, with one digit, ...  */
#define far 3844 /* ... and `C`, with two.  */

char *
mangled (char kind, const char *name)
{
    chars_t all = { 0 }, to = { 0 };
    nums_t starts = { 0 }; /* Of the parts in ALL.  */
    struct walk w = { 0 };

    for (const char *at = name; *at;)
    {
        push (&starts, all.n);
        at += putpart (&all, &w, at);
    }

    push (&starts, all.n);
    addtext (&to, "_L_", kind ? 3 : 2);

    if (kind)
        push (&to, kind);

    for (uint32_t k = 0; k + 1 < starts.n;)
    {
        uint32_t at = starts.at[k], from = 0, most = 0, next = k + 1;

        /* Look for the longest parts from here on that were there.  */
        for (uint32_t i = 0; i + least <= at && i < far; i++)
        {
            uint32_t n = 0;

            if (all.at[i] != all.at[at])
                continue;

            while (i + n < at && at + n < all.n && n < least + near - 1
                   && all.at[i + n] == all.at[at + n])
                n++;

            uint32_t end = k;

            while (end + 1 < starts.n && starts.at[end + 1] <= at + n)
                end++;

            n = starts.at[end] - at;

            uint32_t cost = i < near ? 3 : 4;

            if (n >= least && n > cost && n - cost > most)
                most = n - cost, from = i, next = end;
        }

        if (!most)
            addtext (&to, all.at + at, starts.at[k + 1] - at);
        else
        {
            push (&to, from < near ? 'B' : 'C');

            if (from >= near)
                push (&to, base[from / near]);

            push (&to, base[from % near]);
            push (&to, base[starts.at[next] - at - least]);
        }

        k = next;
    }

    char *text = print ("%.*s", (int)to.n, to.at);

    vecdrop (&all);
    vecdrop (&to);
    vecdrop (&starts);
    vecdrop (&w.open);

#ifndef NDEBUG
    /* Reading it has to give the same name.  */
    const char *back = demangled (text);
    size_t extra = back ? strlen (back) - strlen (name) : 0;

    if (!back || strlen (back) < strlen (name) || strcmp (back + extra, name))
        die ("the symbol %s is not `%s`", text, name);
#endif

    return text;
}

/* Return the number of the digit C, or -1.  */
static int
digit (char c)
{
    const char *at = c ? strchr (base, c) : NULL;

    return at ? (int)(at - base) : -1;
}

/* Return the length of the part at TEXT, or 0 if there is none.  */
static size_t
partat (const char *text)
{
    size_t digits = strspn (text, "0123456789");

    if (digits)
    {
        size_t n = strtoul (text, NULL, 10) + digits;

        n += text[digits] == '_';

        return digits < 6 && strlen (text) >= n ? n : 0;
    }

    if (*text == 'X')
        return isxdigit ((unsigned char)text[1])
                       && isxdigit ((unsigned char)text[2])
                   ? 3
                   : 0;

    if (*text && strchr ("AVW", *text))
        return 1 + strspn (text + 1, "0123456789");

    return *text ? 1 : 0;
}

/* Write what the part TEXT with N letters means to TO.  Return whether it means
   something.  */
static bool
getpart (chars_t *to, struct walk *w, const char *text, size_t n)
{
    bool isword_ = isdigit ((unsigned char)*text);

    for (size_t i = 0; i < countin (words); i++)
        isword_ |= *text == words[i].letter;

    if (isword_ && w->before == b_word)
        addtext (to, "::", 2);

    if (isdigit ((unsigned char)*text))
    {
        size_t digits = strspn (text, "0123456789");

        digits += text[digits] == '_';
        addtext (to, text + digits, n - digits);
        w->before = b_word;

        return true;
    }

    w->before = isword_ ? b_word : b_none;

    for (size_t i = 0; i < countin (words); i++)
        if (*text == words[i].letter)
            return addtext (to, words[i].text, strlen (words[i].text)), true;

    for (size_t i = 0; i < countin (marks); i++)
        if (*text == marks[i].letter)
        {
            addtext (to, marks[i].text, strlen (marks[i].text));

            if (marks[i].close)
                push (&w->open, marks[i].close);

            return true;
        }

    switch (*text)
    {
    case 'u':
        addtext (to, "()", 2);
        w->before = b_word;
        return true;

    case 'E':
        if (!w->open.n)
            return false;

        push (to, w->open.at[--w->open.n]);
        w->before = b_word;
        return true;

    case 'A':
    case 'V':
    case 'W':
        addtext (to, *text == 'A' ? "; " : "-",
                 *text == 'A'   ? 2
                 : *text == 'W' ? 1
                                : 0);
        addtext (to, text + 1, n - 1);
        w->before = b_number;
        return n > 1;

    case 'X':
        push (to, (char)strtol (print ("%.2s", text + 1), NULL, 16));
        return true;
    }

    return false;
}

char *
demangled (const char *symbol)
{
    chars_t all = { 0 }, to = { 0 };
    struct walk w = { 0 };
    char *text = NULL;
    const char *at = symbol + 2;
    char kind = 0;

    if (strncmp (symbol, "_L", 2))
        return NULL;

    if (*at == '_' && at[1])
        kind = at[1], at += 2;

    /* First what stands for something before it.  */
    while (*at)
    {
        if (*at != 'B' && *at != 'C')
        {
            size_t n = partat (at);

            if (!n)
                goto done;

            addtext (&all, at, n);
            at += n;
            continue;
        }

        int high = *at == 'C' ? digit (at[1]) : 0;

        at += *at == 'C' && high >= 0;

        int low = digit (at[1]), size = low < 0 ? -1 : digit (at[2]);
        uint32_t from = high * near + low;

        if (high < 0 || size < 0 || from + size + least > all.n)
            goto done;

        for (int i = 0; i < size + least; i++)
            push (&all, all.at[from + i]);

        at += 3;
    }

    push (&all, 0);

    for (const char *x = all.at; *x;)
    {
        size_t n = partat (x);

        if (!n || !getpart (&to, &w, x, n))
            goto done;

        x += n;
    }

    text = print ("%.*s", (int)to.n, to.at);

done:
    vecdrop (&all);
    vecdrop (&to);
    vecdrop (&w.open);

    return !text || !kind ? text
           : kind == 's'  ? print ("static %s", text)
           : kind == 't'  ? print ("table of %s", text)
           : kind == 'p'  ? print ("places of %s", text)
           : kind == 'x'  ? print ("lem %s", text)
                          : NULL;
}
