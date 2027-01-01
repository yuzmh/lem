/* type.h - Types and their layout.

   Part of the Melo project, under the MIT License.
   SPDX-License-Identifier: MIT.  */

#ifndef MELO_TYPE_H
#define MELO_TYPE_H

#include "front/tree.h"

#ifdef __cplusplus
extern "C"
{
#endif

/* Features and capabilities, which are bits of one set.  */

#define featurelist(x)                                                         \
    x (f16) x (f80) x (f128) x (macro) x (float) x (generic) x (mem) x (ffi)   \
        x (asm)

enum feature
{
#define x(name) i_##name,
    featurelist (x)
#undef x
        numfeatures
};

#define bit(i) (1u << (i))
#define f_unsafe (bit (i_mem) | bit (i_ffi) | bit (i_asm))
#define f_all (bit (numfeatures) - 1)
#define f_default (f_all & ~(bit (i_f16) | bit (i_f80) | bit (i_f128)))

/* What a scope may use, and what no scope inside it can turn on again.  */
struct feats
{
    uint16_t on, locked;
    bool isquiet; /* No warnings about what nobody uses.  */
};

typedef struct feats feats_t;

/* Types.  */

enum kind
{
    t_none,
    t_never,
    t_bool,
    t_int,
    t_float,
    t_tree, /* Expr, which only exists while the compiler runs.  */
    t_ref,
    t_ptr,
    t_fn, /* A function: ARGS has its parameters and its result.  */
    t_array,
    t_slice,
    t_str,
    t_dyn, /* Any type with the trait DECL<ARGS>, or like the function OF.  */
    t_tuple,
    t_gen,     /* What function VALUE makes, which gives an OF.  */
    t_closure, /* ARGS has its parts, VALUE its number and OF its name.  */
    t_struct,
    t_enum,
    t_refine,
    t_value, /* A number as an argument in <>.  */
    t_later  /* One that a later use tells.  */
};

/* Values of these have no known size, so they are behind a reference.  */
#define isunsized(kind) ((kind) >= t_slice && (kind) <= t_dyn)

/* A type takes one line of the cache.  */
struct type
{
    uint8_t kind;
    uint8_t state; /* Of the layout: 0 unknown, 1 in work, 2 known, 3 for
                      a closure whose parts are not known yet.  */
    uint8_t bits;
    uint8_t borrows; /* Of `borrowing`: 0 unknown, 1 no, 2 yes.  */
    uint8_t keeps;   /* The same of `keepsown`.  */
    uint8_t depth;   /* How many types are around the innermost one in it.  */

    bool ismut : 1;     /* For references and pointers.  */
    bool isopen : 1;    /* It stands for the integer type OF.  */
    bool issigned : 1;  /* For integers, and for values.  */
    bool iscopy : 1;    /* From here on, the layout.  */
    bool isdrop : 1;    /* Something happens at its end.  */
    bool hasref : 1;    /* It has a reference somewhere in it.  */
    bool hasatomic : 1; /* It has an atomic somewhere in it.  */
    bool haslink : 1;   /* It has a reference or a function in it.  */
    bool ispacked : 1;  /* Its fields have no gaps, and any address.  */
    bool isown : 1;     /* It has a function `drop` of its own.  */

    uint16_t feats; /* The features that it needs.  */
    uint16_t align;
    type_t of; /* The element, or what a reference points to.  */
    uint64_t size;
    uint64_t hash; /* The same in all runs.  */

    union
    {
        /* The length of an array, or a value.  For a refinement, the number of
           its limits, or 0.  */
        uint64_t value;

        /* Of an enum.  */
        struct
        {
            list_t numbers; /* Of the variants, as `tag` tells them.  */
            uint32_t tagat; /* Where the number of a variant is.  */
        };
    };

    uint32_t niche; /* Of an enum: its place in `niches`, or 0.  */
    decl_t decl;
    list_t args;   /* Arguments in <>, or the parts of a tuple.  */
    list_t fields; /* Types: of the fields, or of the parts of variants.  */
    list_t places; /* Their offsets.  */
};

typedef struct type typeinfo_t;

extern table (typeinfo_t) types;

#define T(t) (types.at + (t))

/* Types with fixed numbers.  */
enum
{
    ty_never = 1,
    ty_unit,
    ty_bool,
    ty_tree,
    ty_str,
    ty_u8,
    ty_u16,
    ty_u32,
    ty_u64,
    ty_u128,
    ty_usize,
    ty_i8,
    ty_i16,
    ty_i32,
    ty_i64,
    ty_i128,
    ty_isize,
    ty_f16,
    ty_f32,
    ty_f64,
    ty_f80,
    ty_f128,
    ty_last = ty_f128
};

/* Make all tables, and the native types.  This comes before all else.  */
void startall (void);

/* Give `usize` and `isize` the size of an address of the target.  */
void sizewords (void);

/* Return a list of the types of the parts of T, a struct or an enum, whose
   declaration has them.  For an enum these are tuples.  */
list_t partsof (type_t t);

/* Return the numbers of the variants of the enum T.  */
list_t numbersof (type_t t);

/* Return the type that carries the number of the variants of T.  */
type_t tagof (type_t t);

/* An enum without a tag: its variant BIG has a field that never is one of COUNT
   values from FIRST on, and these stand for the other variants.  The field is
   an AS at the place `tagat` of the enum.  */
struct niche
{
    type_t as;
    uint32_t big;
    uint64_t first, count;
};

typedef struct niche niche_t;

extern table (niche_t) niches;

/* Return the number of the variant that the T at FROM has.  */
uint32_t readtag (type_t t, const char *from);

/* Return the size of what tells the variant of a T.  */
uint32_t tagsize (type_t t);

/* Set IS to the tag of variant V of the enum T.  Return false if it has none,
   as its own field says it.  */
bool tagfor (type_t t, uint32_t v, uint64_t *is);

/* Return whether the eight bytes at AT in a T are a pointer.  */
bool haspointerat (type_t t, uint64_t at);

/* Turn the bytes of each number in the T at AT around, for a target where the
   largest comes first.  Addresses stay as they are.  */
void turn (type_t t, char *at);

/* Return the type with these parts.  */
type_t typeref (type_t to, bool ismut);
type_t typeptr (type_t to, bool ismut);
type_t typearray (type_t of, uint64_t n);

/* Return how many numbers a T has, an array of them or of such arrays, and set
   OF to their type.  Return 0 if it is none, or too long for `s_lanes`.  */
#define mostlanes 128
uint32_t lanesof (type_t t, type_t *of);
type_t typeslice (type_t of);
type_t typetuple (list_t parts);
type_t typevalue (uint64_t value, type_t of);

/* Return `gen<OF>`, that of generator number I, or 0 if any is meant.  NAME
   says all of it.  */
type_t typegen (type_t of, uint32_t i, const char *name);
type_t typefn (list_t sign);
type_t typedyn (decl_t trait, list_t args);

/* Return the type of all that can be called like the type SIGN, a fn(...).
   With ISMUT, a call can change it.  */
type_t typecall (type_t sign, bool ismut);
type_t typenamed (uint8_t kind, decl_t d, list_t args);

/* Return a type for closure number I with PARTS in it.  It is OLD if this is
   not 0 and has the same parts.  */
type_t typefun (sym_t name, uint32_t i, list_t parts, type_t old);

/* Return the native type called NAME, or 0.  */
type_t typeby (sym_t name);

/* Return T with its layout, which `newlayout` finds the first time.  */
typeinfo_t *newlayout (type_t t);

static inline typeinfo_t *
layout (type_t t)
{
    return __atomic_load_n (&T (t)->state, __ATOMIC_ACQUIRE) == 2
               ? T (t)
               : newlayout (t);
}

/* Set LOW and HIGH to the numbers that a T, an integer type, can have, as far
   as its conditions compare it with numbers.  */
void limitsof (type_t t, wide_t *low, wide_t *high);
void walklimits (struct store *w);

/* Return whether a T can have references in it, or behind pointers in it.  */
bool borrowing (type_t t);

/* Return whether whoever has a T can store a value that borrows behind it.  */
bool canstore (type_t t);

/* Return whether something that a T refers to can have references in it.  */
bool borrowsdeep (type_t t);

/* Return whether a reference in a T can be one to a part of this T.  */
bool keepsown (type_t t);

/* Return the type below refinements, which `newbase` looks for.  */
type_t newbase (type_t t);

static inline type_t
baseof (type_t t)
{
    return T (t)->isopen || T (t)->kind == t_refine ? newbase (t) : t;
}

/* Return the type of a number that nobody gave one.  It stands for an integer
   type that its first use tells: SETTYPE sets it, REAL returns it, or T itself
   if it is not known, and FIXED makes it an i32 in this case.  */
type_t typeopen (void);

/* Return a new type that a later use tells.  */
type_t typelater (void);
void settype (type_t t, type_t to);
type_t real (type_t t);
type_t fixed (type_t t);

/* The same, but in a trial, a number without a type waits for more uses.  */
type_t kept (type_t t);

/* Return the text of T for errors and names.  */
const char *typetext (type_t t);

/* Return whether values of T are kept in registers, and whether they are a
   pointer with a length.  */
bool isscalar (type_t t);
bool isfat (type_t t);

/* Return the smallest and the largest value of an integer type.  U128 has a
   largest value that does not fit, so this returns that of i128 for it.  */
wide_t typemin (type_t t);
wide_t typemax (type_t t);

/* Return V as a value of the integer type T, without the bits above it.  */
uwide_t wrap (type_t t, uwide_t v);

#ifdef __cplusplus
}
#endif

#endif /* MELO_TYPE_H */
