/* lex.re - Tokens, with re2c.

   Part of the LEM project, under the MIT License.
   SPDX-License-Identifier: MIT

   Each text has a zero behind it, so no rule has to ask for the end.  */

#include "lem.h"
#include <string.h>

__typeof__ (ints) ints;

/* Return the token KIND from START to END.  */
#define give(k) ((tok_t){ k, at (start), at (YYCURSOR), 0, 0 })
#define at(p) (pos + (uint32_t)((p) - base))

/* Return the value of the hexadecimal digit C.  */
static unsigned
digit (char c)
{
    return c <= '9' ? c - '0' : (c | 32) - 'a' + 10;
}

/* Write the code point C as UTF-8 to TO, and return the bytes.  */
static unsigned
utf8 (char *to, uint32_t c)
{
    if (c < 0x80)
        return to[0] = c, 1;

    unsigned n = c < 0x800 ? 2 : c < 0x10000 ? 3 : 4;

    for (unsigned i = n; --i; c >>= 6)
        to[i] = 0x80 | (c & 63);

    to[0] = (0xf00 >> n) | c;

    return n;
}

/* Read one character at *FROM, which may begin with a backslash, to TO, and
   return its bytes, or 0 if it is wrong.  CODE gets its number.  */
static unsigned
character (const char **from, char *to, uint32_t *code)
{
    const char *p = *from;
    unsigned char c = *p++;

    if (c != '\\')
    {
        unsigned n = c < 0x80 ? 1 : c < 0xe0 ? 2 : c < 0xf0 ? 3 : 4;

        *code = n == 1 ? c : c & (0x7f >> n);
        to[0] = c;

        for (unsigned i = 1; i < n; i++)
        {
            if ((*p & 0xc0) != 0x80)
                return 0;

            *code = *code << 6 | (*p & 63);
            to[i] = *p++;
        }

        *from = p;

        return n;
    }

    c = *p++;
    *code = c == 'n'   ? '\n'
            : c == 't' ? '\t'
            : c == 'r' ? '\r'
            : c == '0' ? 0
                       : c;

    if (c == 'x')
    {
        *code = digit (p[0]) << 4 | digit (p[1]);
        p += 2;
        *from = p;
        to[0] = *code;

        return 1;
    }

    if (c == 'u')
    {
        *code = 0;

        for (p++; *p != '}'; p++)
            *code = *code << 4 | digit (*p);

        p++;

        if (*code > 0x10ffff || (*code >= 0xd800 && *code < 0xe000))
            return 0;
    }

    *from = p;

    return utf8 (to, *code);
}

/* Read the integer from START to END.  */
static tok_t
integer (const char *start, const char *end, uint32_t pos)
{
    tok_t t = { k_int, pos, pos + (uint32_t)(end - start), 0, 0 };
    const char *p = start;
    unsigned radix = 10;
    uwide_t v = 0;

    if (*p == '0' && (p[1] == 'x' || p[1] == 'b' || p[1] == 'o'))
    {
        radix = p[1] == 'x' ? 16 : p[1] == 'b' ? 2 : 8;
        p += 2;
    }

    for (; p < end; p++)
    {
        if (*p == '_')
            continue;

        /* Letters that are no digits begin the type.  */
        unsigned d = *p >= '0' && *p <= '9' ? (unsigned)(*p - '0')
                     : radix == 16 && ((*p | 32) >= 'a' && (*p | 32) <= 'f')
                         ? digit (*p)
                         : 99;

        if (d == 99)
            break;

        if (d >= radix || __builtin_mul_overflow (v, radix, &v)
            || __builtin_add_overflow (v, d, &v))
        {
            t.kind = k_bad;
            return t;
        }
    }

    if (p < end)
        t.suffix = intern (p, end - p);

    t.value = ints.n;
    ints.at[ints.n++] = v;

    return t;
}

/* Read the float from START to END.  */
static tok_t
decimal (const char *start, const char *end, uint32_t pos)
{
    tok_t t = { k_float, pos, pos + (uint32_t)(end - start), 0, 0 };
    char *text = take (end - start + 1), *to = text;
    const char *p = start;

    for (; p < end && *p != 'f'; p++)
        if (*p != '_')
            *to++ = *p;

    t.value = intern (text, to - text);
    t.suffix = p < end ? intern (p, end - p) : 0;

    return t;
}

/* Return where the comment around TEXT has its last `*`, or where the text
   ends.  Comments nest.  */
static const char *
commentend (const char *text)
{
    for (int depth = 1; *text; text++)
    {
        int more = text[0] == '/' && text[1] == '*'   ? 1
                   : text[0] == '*' && text[1] == '/' ? -1
                                                      : 0;

        if (!(depth += more))
            break;

        text += more != 0;
    }

    return text;
}

/* Return the `"` with N `#` behind it that ends the raw text at TEXT, or the
   end of all.  */
static const char *
rawend (const char *text, size_t n)
{
    while (*text && (*text != '"' || strspn (text + 1, "#") < n))
        text++;

    return text;
}

tok_t
lex (const char **cursor, const char *base, uint32_t pos)
{
    const char *YYCURSOR = *cursor, *YYMARKER, *start;
    tok_t t;

#define end(...)                                                               \
    do                                                                         \
    {                                                                          \
        t = (__VA_ARGS__);                                                     \
        *cursor = YYCURSOR;                                                    \
        return t;                                                              \
    } while (0)

again:
    start = YYCURSOR;

    /*!re2c
    re2c:define:YYCTYPE = "unsigned char";
    re2c:yyfill:enable = 0;

    letter  = [a-zA-Z_];
    name    = letter [a-zA-Z0-9_]*;
    digits  = [0-9] [0-9_]*;
    high    = [\x80-\xff];
    hex     = [0-9a-fA-F];
    escape  = "\\" ([ntr0\\"'] | "x" hex hex | "u{" hex{1,6} "}");

    "\x00"              { end (YYCURSOR--, give (k_end)); }
    [ \t\r\n]+          { goto again; }
    "//"                { YYCURSOR = strchrnul (YYCURSOR, '\n'); goto again; }
    "/*"                { goto comment; }

    "as"       { end (give (k_as)); }
    "break"    { end (give (k_break)); }
    "const"    { end (give (k_const)); }
    "continue" { end (give (k_continue)); }
    "else"     { end (give (k_else)); }
    "enum"     { end (give (k_enum)); }
    "extern"   { end (give (k_extern)); }
    "false"    { end (give (k_false)); }
    "fn"       { end (give (k_fn)); }
    "for"      { end (give (k_for)); }
    "if"       { end (give (k_if)); }
    "impl"     { end (give (k_impl)); }
    "in"       { end (give (k_in)); }
    "let"      { end (give (k_let)); }
    "loop"     { end (give (k_loop)); }
    "macro"    { end (give (k_macro)); }
    "match"    { end (give (k_match)); }
    "mod"      { end (give (k_mod)); }
    "mut"      { end (give (k_mut)); }
    "pub"      { end (give (k_pub)); }
    "return"   { end (give (k_return)); }
    "static"   { end (give (k_static)); }
    "struct"   { end (give (k_struct)); }
    "trait"    { end (give (k_trait)); }
    "true"     { end (give (k_true)); }
    "type"     { end (give (k_type)); }
    "use"      { end (give (k_use)); }
    "where"    { end (give (k_where)); }
    "while"    { end (give (k_while)); }
    "yield"    { end (give (k_yield)); }

    name
    {
        t = give (k_name);
        t.value = intern (start, YYCURSOR - start);
        end (t);
    }

    "0x" [0-9a-fA-F_]+ ([ui] [a-z0-9]+)? | "0" [bo] [0-9_]+ ([ui] [a-z0-9]+)?
    | digits ([ui] [a-z0-9]+)?
    {
        end (integer (start, YYCURSOR, at (start)));
    }

    digits "." digits ([eE] [+-]? digits)? ("f" [0-9]+)?
    | digits [eE] [+-]? digits ("f" [0-9]+)? | digits "f" [0-9]+
    {
        /* `a.0.1` has two fields and no float; `0..0.1` has one.  */
        if (start - base > 1 && start[-1] == '.' && start[-2] != '.')
        {
            YYCURSOR = start + strspn (start, "0123456789");
            end (integer (start, YYCURSOR, at (start)));
        }

        end (decimal (start, YYCURSOR, at (start)));
    }

    digits name { end (give (k_bad)); }

    "r" "#"* ["]
    {
        /* Nothing has a meaning in it but as many `#` as before it.  */
        const char *first = YYCURSOR, *last;
        size_t n = first - start - 2;

        last = rawend (first, n);
        YYCURSOR = *last ? last + 1 + n : last;
        t = give (*last ? k_text : k_bad);
        t.value = intern (first, last - first);
        end (t);
    }

    ["] ([^"\\\x00] | escape | "\\" "\r"? "\n")* ["]
    {
        /* A character never takes more bytes than its escape.  */
        char *text = take (YYCURSOR - start), *to = text;
        const char *p = start + 1;
        uint32_t code;

        t = give (k_text);

        while (p < YYCURSOR - 1)
        {
            /* The line goes on where the next one has its first letter.  */
            if (*p == '\\' && (p[1] == '\n' || p[1] == '\r'))
            {
                p += 1 + strspn (p + 1, " \t\r\n");
                continue;
            }

            unsigned n = character (&p, to, &code);

            if (!n)
            {
                t.kind = k_bad;
                break;
            }

            to += n;
        }

        t.value = intern (text, to - text);
        end (t);
    }

    ['] ([^'\\\x00\n\x80-\xff] | escape | high+) [']
    {
        const char *p = start + 1;
        char bytes[4];
        uint32_t code = 0;

        t = give (k_int);

        if (!character (&p, bytes, &code) || p != YYCURSOR - 1)
            t.kind = k_bad;

        t.value = ints.n;
        ints.at[ints.n++] = code;
        end (t);
    }

    ['] name
    {
        t = give (k_label);
        t.value = intern (start + 1, YYCURSOR - start - 1);
        end (t);
    }

    "@"   { end (give (k_at)); }
    "("   { end (give (k_open)); }
    ")"   { end (give (k_close)); }
    "["   { end (give (k_left)); }
    "]"   { end (give (k_right)); }
    "{"   { end (give (k_begin)); }
    "}"   { end (give (k_finish)); }
    ","   { end (give (k_comma)); }
    ";"   { end (give (k_semi)); }
    ":"   { end (give (k_colon)); }
    "::"  { end (give (k_path)); }
    "."   { end (give (k_dot)); }
    ".."  { end (give (k_to)); }
    "..=" { end (give (k_upto)); }
    "..." { end (give (k_more)); }
    "->"  { end (give (k_arrow)); }
    "=>"  { end (give (k_then)); }
    "#"   { end (give (k_hash)); }
    "$"   { end (give (k_dollar)); }
    "?"   { end (give (k_try)); }
    "="   { end (give (k_set)); }
    "+"   { end (give (k_add)); }
    "-"   { end (give (k_sub)); }
    "*"   { end (give (k_mul)); }
    "/"   { end (give (k_div)); }
    "%"   { end (give (k_rem)); }
    "&"   { end (give (k_and)); }
    "|"   { end (give (k_or)); }
    "^"   { end (give (k_xor)); }
    "<<"  { end (give (k_shl)); }
    ">>"  { end (give (k_shr)); }
    "=="  { end (give (k_eq)); }
    "!="  { end (give (k_ne)); }
    "<"   { end (give (k_lt)); }
    "<=>" { end (give (k_cmp)); }
    "<="  { end (give (k_le)); }
    ">"   { end (give (k_gt)); }
    ">="  { end (give (k_ge)); }
    "+%"  { end (give (k_addw)); }
    "-%"  { end (give (k_subw)); }
    "*%"  { end (give (k_mulw)); }
    "&&"  { end (give (k_both)); }
    "||"  { end (give (k_either)); }
    "!"   { end (give (k_not)); }
    "+="  { end (give (k_setadd)); }
    "-="  { end (give (k_setsub)); }
    "*="  { end (give (k_setmul)); }
    "/="  { end (give (k_setdiv)); }
    "%="  { end (give (k_setrem)); }
    "&="  { end (give (k_setand)); }
    "|="  { end (give (k_setor)); }
    "^="  { end (give (k_setxor)); }
    "<<=" { end (give (k_setshl)); }
    ">>=" { end (give (k_setshr)); }
    "+%=" { end (give (k_setaddw)); }
    "-%=" { end (give (k_setsubw)); }
    "*%=" { end (give (k_setmulw)); }

    *     { end (give (k_bad)); }
    */

comment:
    YYCURSOR = commentend (YYCURSOR);

    if (!*YYCURSOR)
        end (give (k_bad));

    YYCURSOR += 2;
    goto again;
}

const char *
skipblock (const char *text)
{
    const char *YYCURSOR = text, *YYMARKER;
    int depth = 0;

    for (;;)
    {
        const char *start = YYCURSOR;

        /*!re2c
        "\x00" { return NULL; }
        "{"    { depth++; continue; }

        "}"
        {
            if (!--depth)
                return YYCURSOR;

            continue;
        }

        "//" { YYCURSOR = strchrnul (YYCURSOR, '\n'); continue; }

        "/*"
        {
            YYCURSOR = commentend (YYCURSOR);
            YYCURSOR += *YYCURSOR ? 2 : 0;
            continue;
        }

        "r" "#"* ["]
        {
            size_t n = YYCURSOR - start - 2;

            YYCURSOR = rawend (YYCURSOR, n);
            YYCURSOR += *YYCURSOR ? n + 1 : 0;
            continue;
        }

        ["] ([^"\\\x00] | "\\" [^\x00])* ["]              { continue; }
        ['] ([^'\\\x00\n\x80-\xff] | escape | high+) ['] { continue; }
        name | digits | [ \t\r\n]+                       { continue; }
        *                                                { continue; }
        */
    }
}
