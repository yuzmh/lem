/* item.h - Modules, declarations, features and attributes.

   Part of the Melo project, under the MIT License.
   SPDX-License-Identifier: MIT.  */

#ifndef MELO_ITEM_H
#define MELO_ITEM_H

#include "native.h"
#include "type.h"

#ifdef __cplusplus
extern "C"
{
#endif

/* Declarations.  */

struct decl
{
    /* What only one kind of declarations has.  */
    union
    {
        decl_t target;      /* What a use stands for.  */
        const char *folder; /* Of a module: where the modules in it are.  */
        map_t numbers;      /* The members of a struct or enum, plus 1.  */

        /* Of a constant or a static.  */
        struct
        {
            type_t type;
            uint32_t blob; /* Its value.  */
        };
    };

    uint8_t kind;   /* That of the tree.  */
    uint8_t state;  /* Of a constant: 0 unknown, 1 in work, 2 known.  */
    uint8_t native; /* The function of the compiler that it is, or 0.  */

    bool ispub : 1;
    bool isextern : 1;
    bool isnamed : 1;  /* Something uses it.  */
    bool ismany : 1;   /* Of a function: its impl is for many types.  */
    bool ischoice : 1; /* The same: for one choice of what is in <>.  */
    bool isblock : 1; /* Of a module: a block, which sees what is around it.  */
    bool isfolder : 1; /* Of a module: it has a folder with more of them.  */
    bool iscopy : 1;   /* Of a type: it is copied, and not moved.  */

    /* How many of the GENERICS belong to the impl: the names of its type, and
       then those of its trait if the body is there.  */
    uint16_t nimpl;
    uint16_t nhead; /* How many are the names of the type.  */
    feats_t feats;
    sym_t name;
    node_t node;
    decl_t mod;  /* The module, or 0 for a root.  */
    node_t impl; /* The impl around a function, or 0, and its module.  A
                    function that comes from the trait has another MOD.  */
    decl_t home;
    list_t attrs;
    list_t generics; /* Trees of what is in <>, first that of the impl.  */
    decl_t of;       /* The declaration of the impl.  */
    decl_t next;     /* The same in an impl of this trait with other <>, or for
                        another choice of the type.  `nextfor` tells which one
                        is for a type.  */
    list_t choice;   /* Of an impl: its types in <>, with 0 for new names.  */
    decl_t trait;    /* Of a function: the trait that its impl is for.  */
    uint32_t from;   /* The call of a macro that made it, or 0.  */
    uint64_t hash;   /* Of its path, or 0.  */
};

typedef struct decl declinfo_t;

extern table (declinfo_t) decls;

#define D(d) (decls.at + (d))

/* Read the program whose first file is PATH.  Folders of dependencies are
   added with `rootadd` before, with the names of files that are only read when
   something names them, or NULL.  Return the first module, whose paths begin
   with NAME if this is not NULL.  With ISALL, all files beside it belong to it.
 */
decl_t load (const char *path, const char *name, feats_t feats, bool isall);
void rootadd (sym_t name, const char *folder, feats_t feats,
              const nums_t *late);

/* The first module of `core`, or 0 without one.  Its names need no `use`.  */
extern decl_t coremod, stdmod;
void coreadd (const char *folder, feats_t feats, const nums_t *late);

/* The same for `std`, whose names all but `core` see.  */
void stdadd (const char *folder, feats_t feats, const nums_t *late);

/* Read the functions of the compiler.  This is the first file.  */
void nativeadd (feats_t feats);

/* Return what NAME is in MOD without a `use`, or 0.  */
decl_t ambient (sym_t name, decl_t mod);

/* Add the standard cask NAME with `rootadd` when a path names it, and return
   whether there is one.  */
extern bool (*addstd) (sym_t name);

/* Let the program itself be the cask NAME, `core` or `std`, as it is when
   somebody works on that.  */
void basehere (sym_t name);

/* Return whether the static D can change at any time, and is used through a
   pointer: with `mut`, or as one of another language.  */
bool isvariable (decl_t d);

/* Return whether D is in `core`.  */
bool iscore (decl_t d);

/* What the compiler uses for something.  The operators have the numbers of
   `enum op`: `!=` uses `==`, and those for an order use `<=>`.  */
enum role
{
    r_assign = o_neg + 1,           /* `a += b`, and then up to `a >>= b`.  */
    r_index = r_assign + o_shr + 1, /* a[i], and one that changes.  */
    r_change,
    r_deref, /* *x, and one that changes.  */
    r_deref_mut,
    r_next, /* The values of a loop.  */
    r_from, /* What `?` makes of an error of another type.  */
    r_drop,
    r_copy,
    r_send,  /* What another thread can have.  */
    r_range, /* What `a..b` is as a value.  */
    r_tuple, /* A macro that makes the impls for tuples.  */
    r_panic, /* The function that ends the program.  */
    r_alloc, /* What an allocator can do, and the one of the program.  */
    r_global,
    r_rem,  /* The function for `%` of two floats.  */
    r_args, /* The static that gets the arguments of the program.  */
    r_count
};

/* Let the compiler use D for what its attributes say.  */
void addroles (decl_t d);

/* Return the declaration for R, or 0.  NEEDROLE fails if there is none.  */
decl_t roleof (uint8_t r);
decl_t needrole (uint8_t r, uint32_t pos);

/* Return the name of the function in the trait for R, or 0.  */
sym_t rolename (uint8_t r);

/* Return the function that the trait for R gives a T, or 0.  */
decl_t methodfor (type_t t, uint8_t r);

/* Return the type of `a <=> b`.  */
type_t ordering (uint32_t pos);

/* Return the enum with a variant NAME that MOD can use without a path, or 0.
 */
decl_t bareof (sym_t name, decl_t mod);

/* Write or read what the files of modules and roles keep.  */
void walkmods (struct store *w);

/* Read the files of the cask D that wait until something names them.  */
void loadlate (decl_t d);

void walkroles (struct store *w);

/* Let paths begin with NAME for the first module D.  */
void rootname (const char *name, decl_t d);

/* Return whether D belongs to the program, and not to a cask that it needs.  */
bool isours (decl_t d);

/* The files that were read or looked for, to know when to build again.  */
extern vec (const char *) probes;

/* What names mean in a declaration: its module, the type Self, and the
   arguments for the names in <>.  Those not known yet are 0.  */
struct env
{
    decl_t mod;
    type_t self;
    list_t names, args; /* The trees of the names, and their types.  */
    feats_t feats;
    decl_t of; /* The impl that this is in, or 0.  */
};

typedef struct env env_t;

/* Return the environment of D for these arguments, and that of the items of
   TRAIT<ARGS> for the type SELF.  */
env_t envof (decl_t d, type_t self, list_t args);
env_t traitenv (decl_t trait, type_t self, list_t args);

/* Return the type that the tree N describes.  */
type_t resolve (node_t n, const env_t *e);

/* Return what the path N names, or 0.  REST gets a name that is left, as that
   of a variant or of an associated function, and OWNER the path before it.  */
decl_t pathof (node_t n, const env_t *e, sym_t *rest, node_t *owner);

/* Return the item of the kind KIND that all of the path N names, or 0.
   NEEDTRAIT fails if it is no trait.  */
decl_t itemat (node_t n, const env_t *e, uint8_t kind);
decl_t needtrait (node_t n, const env_t *e);

/* Return which kind of trees the type N names: 1 for Expr, 2 for Type, 3 for
   Item, 4 for Items, or 0.  */
int treekind (node_t n);

/* Return the macro that the path N names in the module MOD, or 0.  */
decl_t macroof (node_t n, decl_t mod);

/* Return the arguments ARGS for the macro D, as the trees that it wants.  The
   first is of the kind FIRST if this is not 0, and the result of the kind
   RESULT: these numbers are those of `treekind`.  */
list_t checkmacro (decl_t d, list_t args, uint32_t pos, int first, int result);

/* Return the value of N, which has the integer type T.  */
uint64_t numberof (node_t n, type_t t, const env_t *e);

/* Return the position of D, or 0.  */
uint32_t posof (decl_t d);

/* Return the name of part I of T: a field, or a variant.  With V, it is a value
   of variant V.  */
const char *partname (type_t t, int v, uint32_t i);

/* Return the last part of the path NAME, which can have arguments in <>.  */
const char *lastname (const char *name);

/* Return the name of D with its modules.  */
const char *declpath (decl_t d);

/* Return a hash of it, which each declaration only makes once.  */
uint64_t pathhash (decl_t d);

/* Check the declaration D, apart from the bodies of functions.  */
void checkdecl (decl_t d);

/* Return the declaration called NAME in MOD, or 0.  */
decl_t lookup (decl_t mod, sym_t name);

/* Return the module for the items in the block N, which is in the function
   called NAME of the module MOD.  The call FROM of a macro made it, or 0.  */
decl_t blockof (node_t n, decl_t mod, sym_t name, feats_t feats, uint32_t from);

/* Return the declaration for one more name behind D, seen from module FROM.  */
decl_t member (decl_t d, sym_t name, decl_t from, uint32_t pos);

/* Return the function NAME for objects of type T, or 0.  */
decl_t methodof (type_t t, sym_t name);

/* The same for a function, a type or a constant.  */
decl_t memberin (type_t t, sym_t name);

/* Return the function NAME that T has from TRAIT with the arguments ARGS, or
   0.  */
decl_t methodin (type_t t, decl_t trait, list_t args, sym_t name);

/* Return the arguments in <> that the type T tells for what D, a declaration in
   an impl, has from this.  */
list_t implargs (decl_t d, type_t t);

/* Return the arguments that the impl of D has for its trait.  */
list_t traitargs (decl_t d, type_t t);

/* Return the one behind D in its list that is for a T, or 0.  */
decl_t nextfor (decl_t d, type_t t);

/* Return the types in <> of the type that the impl of D is for, with 0 for
   those that are names.  */
list_t choiceof (decl_t d);

/* Return the type that the impl of D is for, or 0 if it is for several.  */
type_t selfof (decl_t d);

/* Fail if another impl for the same types has what D is.  */
void checkalone (decl_t d);

/* Return the argument N for the parameter G in <>.  */
type_t argfor (node_t n, node_t g, const env_t *e);

/* Return D, a type or a constant that T has.  If several impls of its trait
   have one, it is that of the impl E is in, or that a bound in E tells for the
   tree N of T.  */
decl_t meantby (decl_t d, type_t t, const env_t *e, uint32_t pos);

/* Return the type that D, a type in an impl, is for the type T.  */
type_t membertype (decl_t d, type_t t);

/* Return the number of the last one of NAMES, which are parameters in <>, that
   is called NAME, or -1.  */
int nameat (list_t names, sym_t name);

/* Return whether N, a tree or 0, has the type Self somewhere.  DATA is not
   used.  */
bool hasself (node_t n, void *data);

/* Return the one of D, functions of the same trait for the T, that a bound of a
   parameter says, as with `T: Into<u32>`, or 0.  */
decl_t implgiven (decl_t d, type_t t, const env_t *e);

/* Return the types of the arguments that the bound B gives its trait, as E
   knows them.  */
list_t boundargs (node_t b, decl_t trait, const env_t *e);

/* Return why a T does not fit the bound B, whose names are those of E, or
   NULL.  */
const char *misfit (type_t t, node_t b, const env_t *e);

/* Fail at POS if it does not fit.  */
void needsfit (type_t t, node_t b, const env_t *e, uint32_t pos);

/* Return the function NAME that the reference T has as all types that are
   copied, or 0.  What it refers to comes before that.  */
decl_t copymethod (type_t t, sym_t name);

/* Return the function `drop` that an impl of Drop gives T, or 0.  */
decl_t dropof (type_t t);

/* Return the number of the member or variant NAME of D, or -1.  */
int memberof (decl_t d, sym_t name);

/* Return whether code in FROM sees the private parts of module MOD.  */
bool sees (decl_t from, decl_t mod);

/* Fail at POS unless ARGS fit the names in <> of D.  */
void checkargs (decl_t d, list_t args, uint32_t pos);

/* Return whether T is a function that can stand for AS, a type fn(...).  */
bool iscallable (type_t t, type_t as);

/* Return the first type in T that no other thread can have, or 0.  A type is
   fine if all that is in it is, or if an impl promises that it is with all
   types in its <>.  Pointers and objects are not, but atomics are.  */
type_t unsent (type_t t);

/* Return why no other thread can have a T, or NULL if one can.  */
const char *notsent (type_t t);

/* Return whether T has an impl of TRAIT with the arguments ARGS, or with any if
   this is 0.  */
bool implements (type_t t, decl_t trait, list_t args);

/* Check the impl D: all that its trait needs of the type is there.  */
void checkneeds (decl_t d);

/* Return what a loop over a T gives, or 0 if there is none.  */
type_t givenby (type_t t);

/* Return whether the bound B is that of what a loop can go through:
   `Iter<T>`.  */
bool isloopbound (node_t b, const env_t *e);

/* Fail if there is an attribute in ATTRS that has no meaning for the tree N, or
   for a file if this is 0.  */
void checkattrs (list_t attrs, node_t n);

/* Return the text or the name that is argument I of the attribute A, or NULL.
   ATTRTEXT is for the first one of the attribute NAME.  */
const char *attrarg (node_t a, uint32_t i);
const char *attrtext (list_t attrs, sym_t name);

/* Return the number that the attribute A has, a power of two up to MOST, or 0
   if it has none.  */
uint32_t attrnumber (node_t a, uint32_t most);

/* Remember that the code at POS uses D, and warn if it should not.  */
void mention (decl_t d, uint32_t pos);

/* Tell that nobody uses the WHAT called NAME.  */
void unused (feats_t f, uint32_t pos, const char *what, const char *name);

/* Return whether a generic function asks any type for what it has as NAME, as
   gen/once.c found out.  */
bool iswanted (sym_t name);

/* Tell which macro made D, after an error in it.  */
void tellmacro (decl_t d);

/* Return the attribute NAME of a list, or 0.  */
node_t attrof (list_t attrs, sym_t name);

/* Return what `inline` in ATTRS says.  */
uint8_t inliningof (list_t attrs);

/* Return F after the attributes enable, disable and forbid in ATTRS.  */
feats_t scoped (feats_t f, list_t attrs);

/* Return the set of features or capabilities that the arguments of A name.  */
uint32_t featset (node_t a);

/* Fail at POS unless F allows all of WANT.  */
void needs (feats_t f, uint32_t want, uint32_t pos);

/* The names of features.  */
extern const char *const featnames[numfeatures];

#ifdef __cplusplus
}
#endif

/* What only the files that find items use.  */

/* Return a new declaration in MOD for the tree N.  */
decl_t adddecl (decl_t mod, node_t n, sym_t name);

/* Return the first module of the program or the dependency around MOD.  */
decl_t rootof (decl_t mod);

/* Return what NAME means at the beginning of a path in MOD: a cask, or
   something in the first module around MOD.  */
decl_t beginof (sym_t name, decl_t mod, uint32_t pos);

/* Return D, or the static of the program in place of one with `global`.  */
decl_t currentof (decl_t d);

/* Return whether NAME is an attribute of Melo.  */
bool isattr (sym_t name);

/* Add the functions of the impl N in MOD.  */
void addimpl (decl_t mod, node_t n);

/* Call the macro D with ARGS, and add its items to the module that it is in. */
void makeitems (decl_t d, list_t args);

/* The same as `lookup`, but without what is around the block MOD.  */
decl_t lookupin (decl_t mod, sym_t name);

/* Return whether N, an item of a trait or an impl, only says what others have
   to give.  */
bool isbare (node_t n);

#endif /* MELO_ITEM_H */
