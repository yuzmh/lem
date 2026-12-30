/* type.c - Types and their layout.

   Part of the LEM project, under the MIT License.
   SPDX-License-Identifier: MIT

   Equal types have the same number, so comparing two is comparing numbers.
   Layouts are found when somebody asks, as a struct may contain a pointer to
   itself.  */

#include "lem.h"
#include <string.h>

__typeof__ (types) types;

static map_t typeby_hash, natives;

/* Return the number of the type like N.  */
static type_t
add (typeinfo_t n)
{
    uint64_t parts[]
        = { n.kind,
            n.ismut,
            n.issigned,
            n.bits,
            n.value,
            n.of ? T (n.of)->hash : 0,
            n.decl ? hashof (declpath (n.decl), strlen (declpath (n.decl)), 1)
                   : 0 };

    n.hash = hashof (parts, sizeof parts, 0);

    if (n.of)
        n.feats |= T (n.of)->feats;

    each (x, n.args)
    {
        n.hash = hashof (&T (x)->hash, 8, n.hash);
        n.feats |= T (x)->feats;
    }

    uint32_t *at = mapat (&typeby_hash, n.hash | 1);

    if (!*at)
    {
        *at = types.n;
        types.at[types.n++] = n;
    }

    return *at;
}

void
startall (void)
{
    static const struct
    {
        const char *name;
        uint8_t kind;
        bool issigned;
        uint16_t bits;
        uint32_t feats;
    } fixed[] = {
        { "never", t_never, 0, 0, 0 },
        { "()", t_tuple, 0, 0, 0 },
        { "bool", t_bool, 0, 8, 0 },
        { "Expr", t_tree, 0, 32, bit (i_macro) },
        { "str", t_str, 0, 0, 0 },
        { "u8", t_int, 0, 8, 0 },
        { "u16", t_int, 0, 16, 0 },
        { "u32", t_int, 0, 32, 0 },
        { "u64", t_int, 0, 64, 0 },
        { "u128", t_int, 0, 128, 0 },
        { "usize", t_int, 0, 64, 0 },
        { "i8", t_int, 1, 8, 0 },
        { "i16", t_int, 1, 16, 0 },
        { "i32", t_int, 1, 32, 0 },
        { "i64", t_int, 1, 64, 0 },
        { "i128", t_int, 1, 128, 0 },
        { "isize", t_int, 1, 64, 0 },
        { "f16", t_float, 1, 16, bit (i_float) | bit (i_f16) },
        { "f32", t_float, 1, 32, bit (i_float) },
        { "f64", t_float, 1, 64, bit (i_float) },
        { "f80", t_float, 1, 80, bit (i_float) | bit (i_f80) },
        { "f128", t_float, 1, 128, bit (i_float) | bit (i_f128) },
    };

    reserve (&files);
    reserve (&ints);
    reserve (&nodes);
    reserve (&lists);
    reserve (&types);
    reserve (&decls);
    reserve (&insts);
    reserve (&blobs);
    reserve (&expansions);
    lists.at[0] = 0;

    for (uint32_t i = 0; i < sizeof fixed / sizeof *fixed; i++)
    {
        bool issize = i + 1 == ty_usize || i + 1 == ty_isize;

        *mapat (&natives, symof (fixed[i].name)) = i + 1;
        add ((typeinfo_t){ .kind = fixed[i].kind,
                           .issigned = fixed[i].issigned,
                           .bits = fixed[i].bits,
                           .value = issize,
                           .feats = fixed[i].feats });
    }
}

type_t
typeby (sym_t name)
{
    return mapget (&natives, name);
}

type_t
typeopen (void)
{
    types.at[types.n] = *T (ty_i32);
    types.at[types.n].isopen = true;

    return types.n++;
}

type_t
real (type_t t)
{
    while (T (t)->isopen && T (t)->of)
        t = T (t)->of;

    return t;
}

void
settype (type_t t, type_t to)
{
    t = real (t);
    to = real (to);

    if (t != to)
        T (t)->of = to;
}

type_t
fixed (type_t t)
{
    t = real (t);

    if (T (t)->isopen)
        T (t)->of = ty_i32;

    return real (t);
}

type_t
typeref (type_t to, bool ismut)
{
    to = fixed (to);

    return add ((typeinfo_t){ .kind = t_ref, .ismut = ismut, .of = to });
}

type_t
typeptr (type_t to, bool ismut)
{
    to = fixed (to);

    return add ((typeinfo_t){ .kind = t_ptr, .ismut = ismut, .of = to });
}

type_t
typearray (type_t of, uint64_t n)
{
    of = fixed (of);

    return add ((typeinfo_t){ .kind = t_array, .of = of, .value = n });
}

type_t
typeslice (type_t of)
{
    of = fixed (of);

    return add ((typeinfo_t){ .kind = t_slice, .of = of });
}

type_t
typerange (type_t of)
{
    of = fixed (of);

    return add (
        (typeinfo_t){ .kind = t_range, .of = of, .feats = bit (i_range) });
}

type_t
typetuple (list_t parts)
{
    for (uint32_t i = 0; i < countof (parts); i++)
        itemof (parts, i) = fixed (itemof (parts, i));

    return add ((typeinfo_t){ .kind = t_tuple, .args = parts });
}

type_t
typevalue (uint64_t value, type_t of)
{
    return add ((typeinfo_t){ .kind = t_value,
                              .value = value,
                              .of = of,
                              .issigned = T (of)->issigned });
}

type_t
typenamed (uint8_t kind, decl_t d, list_t args)
{
    for (uint32_t i = 0; i < countof (args); i++)
        itemof (args, i) = fixed (itemof (args, i));

    return add ((typeinfo_t){ .kind = kind, .decl = d, .args = args });
}

type_t
baseof (type_t t)
{
    t = real (t);

    while (T (t)->kind == t_refine)
        t = layout (t)->of;

    return t;
}

/* Layout.  */

/* Return N rounded up to a multiple of TO.  */
static uint64_t
roundup (uint64_t n, uint64_t to)
{
    return (n + to - 1) / to * to;
}

/* Add what a part X means for all of T.  */
static void
include (typeinfo_t *t, const typeinfo_t *x)
{
    t->iscopy &= x->iscopy;
    t->isdrop |= x->isdrop;
    t->hasref |= x->hasref;
    t->feats |= x->feats;

    if (x->align > t->align)
        t->align = x->align;
}

/* Place the FIELDS of T one after another.  Unless they are KEPT in this order,
   those with a larger alignment come first, so that there are no gaps.  */
static void
arrange (typeinfo_t *t, list_t fields, bool iskept)
{
    uint32_t n = countof (fields), offsets[n + 1];

    for (uint32_t i = 0; i < n; i++)
        include (t, layout (itemof (fields, i)));

    for (uint32_t align = iskept ? 1 : 16; align; align /= 2)
        for (uint32_t i = 0; i < n; i++)
        {
            const typeinfo_t *x = T (itemof (fields, i));

            if (!iskept && x->align != align)
                continue;

            t->size = roundup (t->size, x->align);
            offsets[i] = t->size;

            if (x->size > INT32_MAX - t->size)
                fail (0, "a type has more than 2 GB");

            t->size += x->size;
        }

    t->fields = fields;
    t->places = listof (offsets, n);
}

/* Return whether the attributes of T ask for this ARG of NAME.  */
static bool
isasked (const typeinfo_t *t, const char *name, const char *arg)
{
    node_t a = attrof (D (t->decl)->attrs, name);

    if (a)
        each (x, N (a)->b) if (N (x)->kind == n_name
                               && !strcmp (textof (N (x)->a), arg)) return true;

    return false;
}

/* Set the layout of the struct or enum T.  */
static void
arrangenamed (typeinfo_t *t, type_t number)
{
    list_t parts = partsof (number);
    node_t align = attrof (D (t->decl)->attrs, "align");

    t->isown = dropof (number) != 0;

    if (t->kind == t_struct)
        arrange (t, parts, isasked (t, "repr", "C"));
    else
    {
        uint32_t n = countof (parts), offsets[n + 1];

        t->numbers = numbersof (number);
        t->state = 2;

        uint32_t tag = layout (tagof (number))->size;

        t->state = 1;
        t->align = tag;

        for (uint32_t i = 0; i < n; i++)
        {
            const typeinfo_t *x = layout (itemof (parts, i));

            include (t, x);
            offsets[i] = roundup (tag, x->align);

            if (offsets[i] + x->size > t->size)
                t->size = offsets[i] + x->size;
        }

        if (t->size < tag)
            t->size = tag;

        t->fields = parts;
        t->places = listof (offsets, n);
    }

    if (align)
    {
        uint32_t pos = N (align)->pos;

        if (countof (N (align)->b) != 1
            || N (itemof (N (align)->b, 0))->kind != n_int)
            fail (pos, "`align` needs one number");

        uwide_t want = ints.at[N (itemof (N (align)->b, 0))->a];

        if (!want || want & (want - 1) || want > 4096)
            fail (pos, "an alignment is a power of two up to 4096");

        if (want > t->align)
            t->align = want;
    }

    if (!isasked (t, "derive", "Copy"))
        t->iscopy = false;
    else if (!t->iscopy || t->isown)
        fail (D (t->decl)->node ? N (D (t->decl)->node)->pos : 0,
              "`%s` cannot be Copy, because %s", typetext (number),
              t->isown ? "it has a function `drop`"
                       : "one of its fields is not");

    t->isdrop |= t->isown;
}

typeinfo_t *
layout (type_t number)
{
    typeinfo_t *t = T (number);

    if (t->state == 2)
        return t;

    if (t->state == 1)
        fail (N (D (t->decl)->node)->pos, "`%s` contains itself; use a pointer",
              typetext (number));

    t->state = 1;
    t->align = 1;
    t->iscopy = true;

    switch (t->kind)
    {
    case t_bool:
        t->size = 1;
        break;

    case t_tree:
    case t_int:
    case t_float:
        t->size = t->bits == 80 ? 16 : t->bits / 8;
        t->align = t->size;
        break;

    case t_ref:
    case t_ptr:
        t->size = isfat (number) ? 16 : 8;
        t->align = 8;
        t->iscopy = t->kind == t_ptr || !t->ismut;
        t->hasref = t->kind == t_ref;
        break;

    case t_array:
    {
        const typeinfo_t *x = layout (t->of);

        include (t, x);

        if (x->size && t->value > INT32_MAX / x->size)
            fail (0, "`%s` has more than 2 GB", typetext (number));

        t->size = x->size * t->value;
        break;
    }

    case t_slice:
        include (t, layout (t->of));
        break;

    case t_tuple:
        arrange (t, t->args, false);
        break;

    case t_range:
    {
        uint32_t ends[] = { t->of, t->of };

        arrange (t, listof (ends, 2), true);
        break;
    }

    case t_struct:
    case t_enum:
        arrangenamed (t, number);
        break;

    case t_refine:
    {
        const typeinfo_t *x = layout (t->of);

        include (t, x);
        t->size = x->size;
        break;
    }
    }

    t->size = roundup (t->size, t->align);
    t->state = 2;

    return t;
}

type_t
tagof (type_t t)
{
    uint32_t most = 0;

    each (x, T (t)->numbers) if (x > most) most = x;

    return most < 256 ? ty_u8 : most < 65536 ? ty_u16 : ty_u32;
}

bool
isfat (type_t t)
{
    t = baseof (t);

    if (T (t)->kind != t_ref && T (t)->kind != t_ptr)
        return false;

    uint8_t kind = T (T (t)->of)->kind;

    return kind == t_slice || kind == t_str;
}

bool
isscalar (type_t t)
{
    uint8_t kind = T (baseof (t))->kind;

    return kind >= t_bool && kind <= t_ptr;
}

/* Numbers.  */

wide_t
typemax (type_t t)
{
    unsigned bits = T (t)->bits - T (t)->issigned;

    return bits >= 127 ? (wide_t)(~(uwide_t)0 >> 1) : ((wide_t)1 << bits) - 1;
}

wide_t
typemin (type_t t)
{
    return T (t)->issigned ? -typemax (t) - 1 : 0;
}

uwide_t
wrap (type_t t, uwide_t v)
{
    unsigned left = 128 - T (t)->bits;

    if (T (t)->kind == t_bool)
        return v & 1;

    return T (t)->issigned ? (uwide_t)((wide_t)(v << left) >> left)
                           : v << left >> left;
}

/* Text.  */

/* Return the text of all in LIST, with commas.  */
static const char *
listtext (list_t list)
{
    const char *text = "";

    each (x, list) text
        = print ("%s%s%s", text, *text ? ", " : "", typetext (x));

    return text;
}

const char *
typetext (type_t number)
{
    const typeinfo_t *t = T (number);

    switch (t->kind)
    {
    case t_none:
        return "?";
    case t_never:
        return "never";
    case t_bool:
        return "bool";
    case t_tree:
        return "Expr";
    case t_str:
        return "str";
    case t_int:
        return t->value ? t->issigned ? "isize" : "usize"
                        : print ("%c%u", t->issigned ? 'i' : 'u', t->bits);
    case t_float:
        return print ("f%u", t->bits);
    case t_ref:
        return print ("&%s%s", t->ismut ? "mut " : "", typetext (t->of));
    case t_ptr:
        return print ("*%s %s", t->ismut ? "mut" : "const", typetext (t->of));
    case t_array:
        return print ("[%s; %" PRIu64 "]", typetext (t->of), t->value);
    case t_slice:
        return print ("[%s]", typetext (t->of));
    case t_range:
        return print ("range<%s>", typetext (t->of));
    case t_tuple:
        return print (countof (t->args) == 1 ? "(%s,)" : "(%s)",
                      listtext (t->args));
    case t_value:
        return t->of == ty_bool ? t->value ? "true" : "false"
               : t->issigned    ? print ("%" PRIi64, (int64_t)t->value)
                                : print ("%" PRIu64, t->value);
    }

    if (!countof (t->args))
        return declpath (t->decl);

    return print ("%s<%s>", declpath (t->decl), listtext (t->args));
}
