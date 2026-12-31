/* type.c - Types.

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

    /* Threads that only look for known types must not change the map.  */
    uint32_t known = mapget (&typeby_hash, n.hash | 1);

    if (known)
        return known;

    uint32_t *at = mapat (&typeby_hash, n.hash | 1);

    if (!*at)
    {
        *at = types.n;
        types.at[types.n++] = n;
    }

    return *at;
}

/* Give each number without a type in LIST one.  */
static void
fixall (list_t list)
{
    for (uint32_t i = 0; i < countof (list); i++)
        itemof (list, i) = kept (itemof (list, i));
}

/* Return a type like N that no other one is equal to.  */
static type_t
addown (typeinfo_t n)
{
    types.at[types.n] = n;

    return types.n++;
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
    reserve (&tables);
    reserve (&asms);
    reserve (&blobs);
    reserve (&expansions);
    reserve (&gens);
    reserve (&niches);
    lists.at[0] = 0;

    for (uint32_t i = 0; i < sizeof fixed / sizeof *fixed; i++)
    {
        bool issize = i + 1 == ty_usize || i + 1 == ty_isize;

        /* That of trees has several names, which are only looked up last.  */
        if (fixed[i].kind != t_tree)
            *mapat (&natives, symof (fixed[i].name)) = i + 1;

        add ((typeinfo_t){ .kind = fixed[i].kind,
                           .issigned = fixed[i].issigned,
                           .bits = fixed[i].bits,
                           .value = issize,
                           .feats = fixed[i].feats });
    }
}

void
sizewords (void)
{
    T (ty_usize)->bits = T (ty_isize)->bits = target.word * 8;
}

type_t
typeby (sym_t name)
{
    return mapget (&natives, name);
}

/* Return N as a new type whose uses tell what it is.  Its hash is its own, so
   no type that is made of it is that of another one.  */
static type_t
addopen (typeinfo_t n)
{
    n.isopen = true;
    n.hash = hashof (&types.n, sizeof types.n, t_later);

    return addown (n);
}

type_t
typeopen (void)
{
    return addopen (*T (ty_i32));
}

type_t
typelater (decl_t d, uint32_t n)
{
    /* A trial needs no real layout.  */
    return addopen ((typeinfo_t){ .kind = t_later,
                                  .state = 2,
                                  .size = target.word,
                                  .align = target.word,
                                  .iscopy = true,
                                  .decl = d,
                                  .value = n });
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

    if (T (t)->isopen && T (t)->kind != t_later)
        T (t)->of = ty_i32;

    return real (t);
}

type_t
kept (type_t t)
{
    return istrial ? real (t) : fixed (t);
}

type_t
typeref (type_t to, bool ismut)
{
    return add ((typeinfo_t){ .kind = t_ref, .ismut = ismut, .of = kept (to) });
}

type_t
typeptr (type_t to, bool ismut)
{
    return add ((typeinfo_t){ .kind = t_ptr, .ismut = ismut, .of = kept (to) });
}

type_t
typearray (type_t of, uint64_t n)
{
    return add ((typeinfo_t){ .kind = t_array, .of = kept (of), .value = n });
}

type_t
typeslice (type_t of)
{
    return add ((typeinfo_t){ .kind = t_slice, .of = kept (of) });
}

type_t
typerange (type_t of)
{
    return add ((typeinfo_t){
        .kind = t_range, .of = kept (of), .feats = bit (i_range) });
}

type_t
typetuple (list_t parts)
{
    fixall (parts);

    return add ((typeinfo_t){ .kind = t_tuple, .args = parts });
}

type_t
typeatomic (type_t of, uint32_t pos)
{
    const typeinfo_t *t = T (of);

    if ((t->kind != t_int || t->bits > 64) && t->kind != t_bool
        && (t->kind != t_ptr || isfat (of)))
        fail (pos, "an atomic is an integer of up to 64 bits, a bool or a "
                   "pointer");

    if (layout (of)->size > target.atomic)
        fail (pos, "%s has no atomics of %u bits", target.name,
              (unsigned)layout (of)->size * 8);

    return add (
        (typeinfo_t){ .kind = t_atomic, .of = of, .feats = bit (i_atomic) });
}

type_t
typefn (list_t sign)
{
    each (x, sign)
        itemof (sign, i_x) = fixed (x);

    return add ((typeinfo_t){ .kind = t_fn, .args = sign });
}

type_t
typedyn (decl_t trait, list_t args)
{
    fixall (args);

    return add ((typeinfo_t){ .kind = t_dyn, .decl = trait, .args = args });
}

type_t
typecall (type_t sign)
{
    return add ((typeinfo_t){ .kind = t_dyn, .of = sign });
}

type_t
typegen (type_t of, uint32_t i, const char *name)
{
    if (!i)
        return add ((typeinfo_t){ .kind = t_gen, .of = of });

    uint64_t hash = hashof (name, strlen (name), t_gen);

    return addown (
        (typeinfo_t){ .kind = t_gen, .value = i, .of = of, .hash = hash });
}

type_t
typefun (sym_t name, uint32_t i, list_t parts, type_t old)
{
    uint64_t hash = hashof (textof (name), lenof (name), t_closure);
    bool issame = old && countof (T (old)->args) == countof (parts);

    each (p, parts)
    {
        issame = issame && itemof (T (old)->args, i_p) == p;
        hash = hashof (&T (p)->hash, 8, hash);
    }

    if (issame)
    {
        T (old)->value = i;
        T (old)->of = name;
        T (old)->hash = hash;

        return old;
    }

    return addown ((typeinfo_t){ .kind = t_closure,
                                 .args = parts,
                                 .value = i,
                                 .of = name,
                                 .hash = hash });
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
    fixall (args);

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

/* Return the text of the first N types in LIST, with commas.  */
static const char *
listtext (list_t list, uint32_t n)
{
    const char *text = "";

    for (uint32_t i = 0; i < n; i++)
        text = print ("%s%s%s", text, i ? ", " : "",
                      typetext (itemof (list, i)));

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
    case t_later:
        return t->decl ? print ("%s<_>", declpath (t->decl)) : "_";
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
    case t_fn:
    {
        uint32_t n = countof (t->args) - 1;
        const char *text = listtext (t->args, n);

        return itemof (t->args, n) == ty_unit
                   ? print ("fn(%s)", text)
                   : print ("fn(%s) -> %s", text,
                            typetext (itemof (t->args, n)));
    }
    case t_atomic:
        return print ("atomic<%s>", typetext (t->of));
    case t_dyn:
        if (t->of)
            return print ("dyn %s", typetext (t->of));

        return print (countof (t->args) ? "dyn %s<%s>" : "dyn %s",
                      declpath (t->decl),
                      listtext (t->args, countof (t->args)));
    case t_gen:
        return t->value ? print ("gen<%s> of %s", typetext (t->of),
                                 F (gens.at[t->value].make)->name)
                        : print ("gen<%s>", typetext (t->of));

    case t_closure:
        return textof (t->of);
    case t_tuple:
        return print (countof (t->args) == 1 ? "(%s,)" : "(%s)",
                      listtext (t->args, countof (t->args)));
    case t_value:
        return t->of == ty_bool ? t->value ? "true" : "false"
               : t->issigned    ? print ("%" PRIi64, (int64_t)t->value)
                                : print ("%" PRIu64, t->value);
    }

    if (!countof (t->args))
        return declpath (t->decl);

    return print ("%s<%s>", declpath (t->decl),
                  listtext (t->args, countof (t->args)));
}
