/* lem.h - What the parts of the compiler share.

   Part of the LEM project, under the MIT License.
   SPDX-License-Identifier: MIT

   One process compiles one program, so the state is global.  Each part only
   knows those before it:

     base.c    memory, hashes, names, sources and errors
     lex.re    tokens
     parse.c   trees
     type.c    types and their layout
     item.c    modules, declarations, features and attributes
     gen.c     checks the types of a function and makes its MIR, in one walk
     match.c   patterns
     mir.c     blocks, dominators, SSA, and what prints MIR
     own.c     moves, borrows and drops
     prove.c   removes the checks that cannot fail
     eval.c    runs MIR in the compiler, for constants and macros
     build.c   units, the cache and the linker
     main.c    the commands

   emit.cc makes machine code with LLVM.  It is a library of its own, which is
   only loaded when something has to be compiled, and so is Z3.

   Trees, types and declarations are numbers: places in tables that never move,
   where 0 is none.  */

#ifndef LEM_H
#define LEM_H

#include <inttypes.h>
#include <stdarg.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C"
{
#endif

#define LEM_VERSION "0.1.0"

typedef __int128 wide_t;
typedef unsigned __int128 uwide_t;

typedef uint32_t sym_t;  /* A name, or the text of a string.  */
typedef uint32_t node_t; /* A tree.  */
typedef uint32_t list_t; /* Numbers in a row: their count comes first.  */
typedef uint32_t type_t;
typedef uint32_t decl_t;
typedef uint32_t inst_t; /* A function with known types.  */

/* Memory.  */

/* A table that grows in place, so that pointers into it stay valid.  */
#define table(t)                                                               \
    struct                                                                     \
    {                                                                          \
        t *at;                                                                 \
        uint32_t n;                                                            \
    }

/* Reserve addresses for table T.  Memory is only taken where it is used.  */
#define reserve(t) ((t)->at = pages (sizeof *(t)->at), (t)->n = 1)

/* A list that may move when it grows.  */
#define vec(t)                                                                 \
    struct                                                                     \
    {                                                                          \
        t *at;                                                                 \
        uint32_t n, cap;                                                       \
    }

#define push(v, ...)                                                           \
    do                                                                         \
    {                                                                          \
        __typeof__ (*(v)->at) item_ = (__VA_ARGS__);                           \
                                                                               \
        if ((v)->n == (v)->cap)                                                \
            (v)->at = grow ((v)->at, &(v)->cap, sizeof *(v)->at);              \
                                                                               \
        (v)->at[(v)->n++] = item_;                                             \
    } while (0)

typedef vec (uint32_t) nums_t;

/* Return addresses for the most items of SIZE bytes that a table can have.  */
void *pages (size_t size);

/* Return SIZE bytes of zeros, which live as long as the process.  */
void *take (size_t size);

/* Return LIST with room for more items of SIZE bytes, and set CAP.  */
void *grow (void *list, uint32_t *cap, size_t size);

/* A map from numbers other than 0 to numbers.  */
struct map
{
    uint64_t *keys;
    uint32_t *values;
    uint32_t n, cap;
};

typedef struct map map_t;

/* Return the place for the value of KEY, which is 0 if it is new.  */
uint32_t *mapat (map_t *m, uint64_t key);

/* Return the value of KEY, or 0.  */
uint32_t mapget (const map_t *m, uint64_t key);

/* Hashes.  */

struct key
{
    uint64_t a, b;
};

typedef struct key lemkey_t; /* 128 bits, which name a file of the cache.  */

/* Return a hash of SIZE bytes that begins with SEED.  */
uint64_t hashof (const void *bytes, size_t size, uint64_t seed);

/* Add SIZE bytes, or the number N, to K.  */
void keyadd (lemkey_t *k, const void *bytes, size_t size);
void keynum (lemkey_t *k, uint64_t n);

/* Names.  */

/* Return the number of the text of SIZE bytes, which may have zeros.  */
sym_t intern (const char *text, size_t size);
sym_t symof (const char *text);

/* Return the text of S, with a zero behind it, and its length.  */
const char *textof (sym_t s);
uint32_t lenof (sym_t s);

/* Return printed text, which lives as long as the process.  */
char *print (const char *format, ...) __attribute__ ((format (printf, 1, 2)));

/* Sources.  */

struct file
{
    const char *path;
    const char *text; /* With a zero behind it.  */
    uint32_t base;    /* The position of its first byte.  */
    uint32_t size;
    nums_t lines; /* Where each line starts in the text.  */
};

typedef struct file file_t;

extern table (file_t) files;

/* Return the number of the file at PATH, or 0 if it cannot be read.  */
uint32_t fileopen (const char *path);

/* Return the number of a file with this text.  */
uint32_t filetext (const char *path, const char *text, size_t size);

/* Return the file, the line and the column of POS.  */
const file_t *fileat (uint32_t pos, uint32_t *line, uint32_t *column);

/* Errors.  */

extern uint32_t errors;

/* What is looked at, for errors that do not know their position.  */
extern uint32_t here;

/* Print an error at POS.  */
void report (uint32_t pos, const char *format, ...)
    __attribute__ ((format (printf, 2, 3)));

/* Print more about the last error.  */
void note (uint32_t pos, const char *format, ...)
    __attribute__ ((format (printf, 2, 3)));

/* The same as report, and leave the declaration or the function.  There is at
   most one error in each, so none follows from another.  */
void fail (uint32_t pos, const char *format, ...)
    __attribute__ ((format (printf, 2, 3), noreturn));

/* Leave without a text, after an error elsewhere.  */
void leave (void) __attribute__ ((noreturn));

/* Print an error of the compiler or the system, and end.  */
void die (const char *format, ...)
    __attribute__ ((format (printf, 1, 2), noreturn));

/* Where errors leave to.  */
struct trap
{
    void *buffer[5];
    struct trap *before;
};

typedef struct trap trap_t;

extern trap_t *traps;

/* Run what follows, and then `untrap`.  This is false after an error.  */
#define trapped(t)                                                             \
    ((t)->before = traps, traps = (t), !__builtin_setjmp ((t)->buffer))
#define untrap(t) (traps = (t)->before)

/* Tokens.  */

enum token
{
    k_end,
    k_name,
    k_int,
    k_float,
    k_text,
    k_bad,

    /* Words.  */
    k_as,
    k_break,
    k_const,
    k_continue,
    k_else,
    k_enum,
    k_extern,
    k_false,
    k_fn,
    k_for,
    k_if,
    k_impl,
    k_in,
    k_let,
    k_loop,
    k_macro,
    k_match,
    k_mod,
    k_mut,
    k_pub,
    k_return,
    k_static,
    k_struct,
    k_trait,
    k_true,
    k_type,
    k_use,
    k_where,
    k_while,

    /* Signs.  */
    k_open,
    k_close,
    k_left,
    k_right,
    k_begin,
    k_finish,
    k_comma,
    k_semi,
    k_colon,
    k_path,
    k_dot,
    k_to,
    k_upto,
    k_arrow,
    k_then,
    k_hash,
    k_dollar,
    k_try,
    k_at,
    k_set,

    /* Operators, in the order of enum op.  */
    k_add,
    k_sub,
    k_mul,
    k_div,
    k_rem,
    k_and,
    k_or,
    k_xor,
    k_shl,
    k_shr,
    k_eq,
    k_ne,
    k_lt,
    k_le,
    k_gt,
    k_ge,
    k_addw,
    k_subw,
    k_mulw,
    k_both,
    k_either,
    k_not,

    /* The same with "=" behind them, up to k_shr.  */
    k_setadd,
    k_setsub,
    k_setmul,
    k_setdiv,
    k_setrem,
    k_setand,
    k_setor,
    k_setxor,
    k_setshl,
    k_setshr
};

struct tok
{
    uint8_t kind;
    uint32_t pos, end;
    uint32_t value;  /* The name, the text, or a place in `ints`.  */
    uint32_t suffix; /* The name of a type behind a number, or 0.  */
};

typedef struct tok tok_t;

/* The integers of the source.  */
extern table (uwide_t) ints;

/* Return the next token of the text at CURSOR, and move it.  BASE is the start
   of the text, and its position is POS.  */
tok_t lex (const char **cursor, const char *base, uint32_t pos);

/* Trees.  */

enum op
{
    o_add,
    o_sub,
    o_mul,
    o_div,
    o_rem,
    o_and,
    o_or,
    o_xor,
    o_shl,
    o_shr,
    o_eq,
    o_ne,
    o_lt,
    o_le,
    o_gt,
    o_ge,
    o_addw, /* These three wrap.  */
    o_subw,
    o_mulw,
    o_both,
    o_either,
    o_not,
    o_neg
};

typedef enum op op_t;

/* The kinds of trees, with what the fields A to D are: a tree (n), a list of
   trees (l), or something else (_).  */
#define treekinds(x)                                                           \
    x (int, "____")     /* a place in `ints`, the type behind it */            \
    x (float, "____")   /* the text, the type */                               \
    x (text, "____")    /* the text */                                         \
    x (bool, "____")    /* 0 or 1 */                                           \
    x (name, "_ln_")    /* the name, arguments <>, the path before it */       \
    x (un, "n___")      /* op */                                               \
    x (bin, "nn__")     /* op */                                               \
    x (set, "nn__")     /* op 0, or an operator plus 1 */                      \
    x (ref, "n___")     /* op is 1 for &mut; as a type, too */                 \
    x (deref, "n___")                                                          \
    x (cast, "nn__")                                                           \
    x (call, "nl__")                                                           \
    x (method, "n_ll")  /* object, name, arguments, arguments <> */            \
    x (field, "n___")   /* object, name */                                     \
    x (index, "nn__")                                                          \
    x (try, "n___")                                                            \
    x (range, "nn__")   /* op is 1 with the end */                             \
    x (new, "nl__")     /* path, list of init */                               \
    x (init, "_n__")    /* name, value or pattern */                           \
    x (tuple, "l___")   /* also a type and a pattern */                        \
    x (array, "l___")                                                          \
    x (repeat, "nn__")  /* also the type [T; N] */                             \
    x (block, "lnl_")   /* statements, last value, attributes, its end */      \
    x (if, "nnn_")                                                             \
    x (is, "nn__")      /* let pattern = value, as a condition */              \
    x (while, "nn__")                                                          \
    x (loop, "n___")                                                           \
    x (for, "nnn_")     /* pattern, values, body */                            \
    x (match, "nl__")                                                          \
    x (arm, "nnn_")     /* pattern, condition, value */                        \
    x (break, "n___")                                                          \
    x (continue, "____")                                                       \
    x (return, "n___")                                                         \
    x (macro, "nl__")   /* name!(arguments) */                                 \
    x (quote, "n___")                                                          \
    x (splice, "n___")  /* $name */                                            \
    x (with, "ln__")    /* attributes, tree */                                 \
    x (let, "nnn_")     /* pattern, type, value */                             \
    x (do, "n___")      /* an expression as a statement */                     \
    x (any, "____")     /* the pattern _ */                                    \
    x (bind, "____")    /* a pattern that is a name; op is 1 for mut */        \
    x (part, "nl__")    /* a pattern: variant (patterns) */                    \
    x (fields, "nl__")  /* a pattern: path { list of init }; op is 1 for .. */ \
    x (alt, "l___")     /* a pattern: a | b */                                 \
    x (ptr, "n___")     /* the type *const T, or *mut T if op is 1 */          \
    x (slice, "n___")   /* the type [T] */                                     \
    x (attr, "_l__")    /* name, arguments */                                  \
    x (fn, "_llt")      /* name, <>, parameters, [result, body] */             \
    x (param, "_n__")   /* name, type; op is 1 for mut */                      \
    x (generic, "_ln_") /* name, bounds, type of a value */                    \
    x (struct, "_ll_")  /* name, <>, members */                                \
    x (member, "_n__")  /* name, type; op is 1 for pub */                      \
    x (enum, "_ll_")    /* name, <>, variants */                               \
    x (variant, "_ln_") /* name, members, number; op is 1 with names */        \
    x (impl, "nnl_")    /* type, trait, functions */                           \
    x (trait, "_ll_")   /* name, <>, functions */                              \
    x (type, "_lnn")    /* name, <>, type, condition */                        \
    x (const, "_nn_")   /* name, type, value */                                \
    x (static, "_nn_")                                                         \
    x (use, "n___")     /* path, new name */                                   \
    x (mod, "_l__")     /* name, items */                                      \
    x (extern, "l___")

enum tree
{
    n_none,
#define x(name, fields) n_##name,
    treekinds (x)
#undef x
};

struct node
{
    uint8_t kind, op;
    bool ispub, ismacro, isconst;
    uint32_t pos;
    uint32_t a, b, c, d;
    /* For names, the expansion of a macro that they come from.  For items, the
       list of their attributes.  */
    uint32_t extra;
};

typedef struct node tree_t;

extern table (tree_t) nodes;
extern table (uint32_t) lists;

#define countof(list) (lists.at[list])
#define itemof(list, i) (lists.at[(list) + 1 + (i)])

/* Run what follows for each X in LIST.  */
#define each(x, list)                                                          \
    for (uint32_t i_##x = 0, x;                                                \
         i_##x < countof (list) && (x = itemof (list, i_##x), (void)x, true);  \
         i_##x++)

/* Return a list of N numbers.  */
list_t listof (const uint32_t *at, uint32_t n);

/* Add a tree and return its number.  */
node_t addnode (uint8_t kind, uint8_t op, uint32_t pos, uint32_t a, uint32_t b,
                uint32_t c, uint32_t d);

/* Return the items of file number F.  ATTRS gets its inner attributes.  */
list_t parse (uint32_t f, list_t *attrs);

/* Return a copy of N for expansion MARK.  Each $name becomes a copy of the tree
   that SPLICE returns.  */
node_t copytree (node_t n, uint32_t mark, node_t (*splice) (sym_t, void *),
                 void *data);

/* Features and capabilities, which are bits of one set.  */

#define featurelist(x)                                                         \
    x (f16) x (f80) x (f128) x (range) x (macro) x (float) x (generic) x (mem) \
        x (ffi) x (asm) x (simd) x (atomic)

enum feature
{
#define x(name) i_##name,
    featurelist (x)
#undef x
        numfeatures
};

#define bit(i) (1u << (i))
#define f_unsafe (bit (i_mem) | bit (i_ffi) | bit (i_asm))
#define f_default (~(bit (i_f16) | bit (i_f80) | bit (i_f128)))

/* What a scope may use, and what no scope inside it can turn on again.  */
struct feats
{
    uint32_t on, locked;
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
    t_array,
    t_slice,
    t_str,
    t_tuple,
    t_range,
    t_struct,
    t_enum,
    t_refine,
    t_value /* A number as an argument in <>.  */
};

struct type
{
    uint8_t kind;
    bool ismut;    /* For references and pointers.  */
    bool isopen;   /* It stands for the integer type OF.  */
    bool issigned; /* For integers, and for values.  */
    uint8_t state; /* Of the layout: 0 unknown, 1 in work, 2 known.  */
    uint16_t bits;
    bool iscopy, isdrop; /* From here on, the layout.  */
    bool hasref;         /* It has a reference somewhere in it.  */
    bool isown;          /* It has a function `drop` of its own.  */
    uint32_t align;
    uint64_t size;
    uint64_t value; /* The length of an array, or a value.  */
    uint64_t hash;  /* The same in all runs.  */
    uint32_t feats; /* The features that it needs.  */
    type_t of;      /* The element, or what a reference points to.  */
    decl_t decl;
    list_t args;    /* Arguments in <>, or the parts of a tuple.  */
    list_t fields;  /* Types: of the fields, or of the parts of variants.  */
    list_t places;  /* Their offsets.  */
    list_t numbers; /* Of the variants, as they are in memory.  */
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

/* Return a list of the types of the parts of T, a struct or an enum, whose
   declaration has them.  For an enum these are tuples.  */
list_t partsof (type_t t);

/* Return the numbers of the variants of the enum T.  */
list_t numbersof (type_t t);

/* Return the type that carries the number of the variants of T.  */
type_t tagof (type_t t);

/* Return the type with these parts.  */
type_t typeref (type_t to, bool ismut);
type_t typeptr (type_t to, bool ismut);
type_t typearray (type_t of, uint64_t n);
type_t typeslice (type_t of);
type_t typerange (type_t of);
type_t typetuple (list_t parts);
type_t typevalue (uint64_t value, type_t of);
type_t typenamed (uint8_t kind, decl_t d, list_t args);

/* Return the native type called NAME, or 0.  */
type_t typeby (sym_t name);

/* Return T with its layout.  */
typeinfo_t *layout (type_t t);

/* Return the type below refinements.  */
type_t baseof (type_t t);

/* Return the type of a number that nobody gave one.  It stands for an integer
   type that its first use tells: SETTYPE sets it, REAL returns it, or T itself
   if it is not known, and FIXED makes it an i32 in this case.  */
type_t typeopen (void);
void settype (type_t t, type_t to);
type_t real (type_t t);
type_t fixed (type_t t);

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

/* Declarations.  */

struct decl
{
    uint8_t kind;  /* That of the tree.  */
    uint8_t state; /* Of a constant: 0 unknown, 1 in work, 2 known.  */
    bool ispub, isextern;
    sym_t name;
    node_t node;
    decl_t mod;  /* The module, or 0 for a root.  */
    node_t impl; /* The impl or trait around a function, or 0.  */
    list_t attrs;
    list_t generics; /* Trees of what is in <>, first that of the impl.  */
    uint32_t nimpl;  /* How many of these belong to the impl.  */
    feats_t feats;
    decl_t target;      /* What a use stands for.  */
    type_t type;        /* Of a constant.  */
    uint32_t blob;      /* The value of a constant.  */
    const char *folder; /* Of a module: where the modules in it are.  */
    map_t numbers;      /* The members of a struct or enum, plus 1.  */
};

typedef struct decl declinfo_t;

extern table (declinfo_t) decls;

#define D(d) (decls.at + (d))
#define N(n) (nodes.at + (n))

/* Read the program whose first file is PATH.  Folders of dependencies are
   added with `rootadd` before.  Return the first module.  */
decl_t load (const char *path, feats_t feats);
void rootadd (const char *name, const char *folder);

/* Read all files in the folder of the module D, for commands that need every
   function.  */
void loadall (decl_t d);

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
};

typedef struct env env_t;

/* Return the environment of D for these arguments.  */
env_t envof (decl_t d, type_t self, list_t args);

/* Return the type that the tree N describes.  */
type_t resolve (node_t n, const env_t *e);

/* Return what the path N names, or 0.  REST gets a name that is left, as that
   of a variant or of an associated function, and OWNER the path before it.  */
decl_t pathof (node_t n, const env_t *e, sym_t *rest, node_t *owner);

/* Return the value of N, which has the integer type T.  */
uint64_t numberof (node_t n, type_t t, const env_t *e);

/* Return the name of D with its modules.  */
const char *declpath (decl_t d);

/* Check the declaration D, apart from the bodies of functions.  */
void checkdecl (decl_t d);

/* Return the declaration called NAME in MOD, or 0.  */
decl_t lookup (decl_t mod, sym_t name);

/* Return the declaration for one more name behind D, seen from module FROM.  */
decl_t member (decl_t d, sym_t name, decl_t from, uint32_t pos);

/* Return the function NAME for objects of type T, or 0.  */
decl_t methodof (type_t t, sym_t name);

/* Return the function `drop` that an impl of Drop gives T, or 0.  */
decl_t dropof (type_t t);

/* Return the number of the member or variant NAME of D, or -1.  */
int memberof (decl_t d, sym_t name);

/* Return whether code in FROM sees the private parts of module MOD.  */
bool sees (decl_t from, decl_t mod);

/* Fail at POS unless ARGS fit the names in <> of D.  */
void checkargs (decl_t d, list_t args, uint32_t pos);

/* Return whether T has an impl of TRAIT.  */
bool implements (type_t t, decl_t trait);

/* Return the attribute NAME of a list, or 0.  */
node_t attrof (list_t attrs, const char *name);

/* Return F after the attributes enable, disable and forbid in ATTRS.  */
feats_t scoped (feats_t f, list_t attrs);

/* Return the set of features or capabilities that the arguments of A name.  */
uint32_t featset (node_t a);

/* Fail at POS unless F allows all of WANT.  */
void needs (feats_t f, uint32_t want, uint32_t pos);

/* The names of features.  */
extern const char *const featnames[numfeatures];

/* MIR.  */

/* An operand: nothing, a place that is read, a place that is given away, or a
   constant.  The kind is in the two upper bits.  */
typedef uint32_t opnd_t;

enum
{
    v_none,
    v_copy,
    v_move,
    v_const
};

#define opnd(kind, i) ((uint32_t)(kind) << 30 | (i))
#define kindof(o) ((o) >> 30)
#define indexof(o) ((o) & 0x3fffffff)

enum projkind
{
    p_deref,
    p_field,  /* Field number A.  */
    p_index,  /* The element whose number is in local A.  */
    p_variant /* The parts of variant A.  */
};

struct proj
{
    uint32_t kind, a;
};

typedef struct proj proj_t;

/* A place in memory: a local, and steps from there.  */
struct place
{
    uint32_t local;
    type_t type;
    uint32_t first, n; /* Its steps.  */
};

typedef struct place place_t;

/* A constant: a number, a text, or bytes.  */
struct constant
{
    type_t type;
    uint8_t kind;
    uwide_t bits;
    uint32_t a; /* The text or the bytes.  */
};

typedef struct constant constant_t;

enum
{
    c_bits,
    c_text, /* A &str.  */
    c_blob,
    c_static /* The address of a static.  */
};

struct local
{
    type_t type;
    sym_t name;
    uint32_t pos;
    bool ismut, isparam;
    bool isborrowed; /* Something has its address.  */
    bool isapart;    /* It is moved in parts, so nobody drops it.  */
    bool islate;     /* It gets its first value after its declaration.  */
    bool isvalue;    /* After `ssa`: it is set once and has no address.  */
};

typedef struct local local_t;

enum stmtkind
{
    s_none,
    s_use,    /* DST = A */
    s_bin,    /* DST = A op B */
    s_un,     /* DST = op A */
    s_cast,   /* DST = A as its type */
    s_ref,    /* DST = &PLACE, or &mut if OP is 1 */
    s_addr,   /* DST = the address of PLACE, as a pointer */
    s_len,    /* DST = the length behind the reference A */
    s_make,   /* DST = the parts in LIST; OP is the variant.  */
    s_fill,   /* DST = an array of A */
    s_tag,    /* DST = the number of the variant in PLACE */
    s_call,   /* DST = function INST (LIST) */
    s_offset, /* DST = the pointer A plus B elements */
    s_check,  /* End the program unless A holds.  */
    s_bound,  /* End the program unless A < B.  */
    s_assume, /* A is known to hold.  */
    s_drop,   /* Drop the value in PLACE, unless the flag A is 0.  */
    s_dead,   /* The end of the local in PLACE.  */
    s_quote,  /* DST = a copy of the tree LIST[0] with these parts.  */
    s_phi     /* DST = one of LIST: pairs of a block and an operand.  */
};

enum why
{
    y_over,
    y_zero,
    y_shift,
    y_bound,
    y_refine,
    y_pre,
    y_post,
    y_inv,
    y_assert,
    y_panic
};

/* Whether a statement can end the program.  */
enum check
{
    x_never,
    x_open, /* Nobody has looked.  */
    x_checked
};

struct stmt
{
    uint8_t kind, op;
    uint8_t why, check;
    uint32_t pos;
    uint32_t dst;   /* A place, or 0.  */
    uint32_t place; /* A second place, or 0.  */
    inst_t fn;      /* The function of a call or a drop.  */
    opnd_t a, b;
    uint32_t list; /* In `lists` of the function: the count comes first.  */
};

typedef struct stmt stmt_t;

enum endkind
{
    e_none,
    e_goto,
    e_if,
    e_return,
    e_stop /* Never reached.  */
};

struct block
{
    vec (stmt_t) stmts;
    uint8_t end;
    opnd_t cond;
    uint32_t to[2];
    nums_t from; /* The blocks before it, after `flow`.  */
    uint32_t idom, order;
};

typedef struct block block_t;

struct mir
{
    vec (local_t) locals; /* 0 is the result, then the parameters.  */
    vec (place_t) places;
    vec (proj_t) projs;
    vec (constant_t) constants;
    vec (block_t) blocks; /* 0 is none, and 1 the first.  */
    nums_t lists;
    nums_t order; /* Reachable blocks, each after what dominates it.  */
    uint32_t *slots, frame; /* Where eval.c keeps the locals.  */
};

typedef struct mir mir_t;

/* What a function may do.  */
enum effect
{
    ef_panic = 1,
    ef_alloc = 2,
    ef_write = 4, /* Change memory that is not its own.  */
    ef_other = 8  /* Anything else, in a function of another language.  */
};

enum
{
    st_new,
    st_work,
    st_owned, /* Its moves and borrows are checked.  */
    st_done,
    st_bad
};

struct inst
{
    decl_t decl;
    type_t self;
    list_t args;
    type_t glue; /* The function that drops this type.  */
    node_t expr; /* Without a declaration: this value in this environment.  */
    env_t env;
    const char *name;
    list_t params;
    type_t result;
    mir_t *mir;
    uint8_t state;
    uint8_t effects;
    bool isextern, isinline;
    bool isused;    /* It runs in the program, and not only in lem.  */
    uint64_t lends; /* The parameters that the result may point into.  */
    uint32_t unit;
    lemkey_t key;
};

typedef struct inst instinfo_t;

extern table (instinfo_t) insts;

#define F(i) (insts.at + (i))

/* Bytes that the compiler computed.  */
struct blob
{
    const void *at;
    uint64_t size;
    uint32_t align;
};

typedef struct blob blob_t;

extern table (blob_t) blobs;

/* Return the function D for these types, with known parameters.  */
inst_t instof (decl_t d, type_t self, list_t args);

/* Return the function that drops T.  It gets a pointer.  */
inst_t glueof (type_t t);

/* Do all work up to STATE for function I, or leave if it has an error.  */
void ensure (inst_t i, uint8_t state);

/* Make the MIR of I.  */
void generate (inst_t i);

/* Return the value of the constant or static D in a blob.  */
uint32_t valueof (decl_t d);

/* Print MIR to standard output.  */
void dump (inst_t i);

/* Add parts of M.  */
uint32_t addlocal (mir_t *m, type_t t, sym_t name, uint32_t pos);
uint32_t addplace (mir_t *m, uint32_t local);
uint32_t addstep (mir_t *m, uint32_t place, uint32_t kind, uint32_t a,
                  type_t t);
opnd_t addconst (mir_t *m, constant_t c);
opnd_t addbits (mir_t *m, type_t t, uwide_t bits);
uint32_t addblock (mir_t *m);

/* Return the type of O.  */
type_t opndtype (const mir_t *m, opnd_t o);

/* Call SEE for each place that S reads, and for its lists.  */
void eachopnd (mir_t *m, stmt_t *s, void (*see) (mir_t *, opnd_t *, void *),
               void *data);

/* Find the order of the blocks, and which dominates which.  */
void flow (mir_t *m);

/* Set each scalar without an address only once.  */
void ssa (mir_t *m);

/* Remove statements whose result nobody needs.  */
void sweep (mir_t *m);

/* Check moves and borrows, and make drops explicit.  */
void own (inst_t i);

/* What to say when each kind of check fails.  */
extern const char *const reasons[];

/* Mark the checks that cannot fail.  */
void prove (inst_t i);
void proveclose (void);

/* The counts of all checks: how many, and by whom they were proven.  */
struct proofs
{
    uint32_t all, byrange, byz3, fromcache, left;
};

extern struct proofs proofs;

/* Copy the parameters from ARGS, run I, and write its result to RESULT.  */
void evaluate (inst_t i, void *const *args, void *result, uint32_t pos);

/* Return the tree that a macro makes of ARGS.  */
node_t expand (inst_t i, list_t args, uint32_t pos);

/* The calls of macros so far.  A name in a tree has the number of its call.  */
struct expansion
{
    decl_t macro;
    uint32_t pos;
    uint32_t before;
};

extern table (struct expansion) expansions;

/* The program.  */

struct options
{
    bool isrelease, isquiet, istimed, isdumped, isllvm, ischecks;
    bool istest;
    unsigned jobs;
    const char *output;
};

extern struct options options;

/* Return the time in milliseconds.  */
double now (void);

/* Return the bytes of the file at PATH and their SIZE, or NULL.  */
char *readall (const char *path, size_t *size);

/* Write a file at once, so that nobody sees half of it.  */
bool writeall (const char *path, const void *bytes, size_t size);

/* The cache of the program: the folder, and one file in it.  */
extern const char *cachedir;
char *cacheload (lemkey_t key, const char *kind, size_t *size);
void cachesave (lemkey_t key, const char *kind, const void *bytes, size_t size);

/* The version of the compiler and the options, for all keys.  */
extern lemkey_t stamp;
void setstamp (void);

/* Find the effects of all functions, and check what attributes promise.  */
void effects (void);

/* Build the functions in ROOTS as the program OUTPUT, with these LIBRARIES.  */
bool build (const inst_t *roots, uint32_t n, const char *output,
            const nums_t *libraries);

/* What emit.cc offers.  */

struct unit
{
    const inst_t *own, *seen; /* Functions of the unit, and small ones of others
                                 that may be copied into it.  */
    uint32_t nown, nseen;
    const inst_t *tests; /* The functions that `main` runs, or its only one.  */
    uint32_t ntests;
    bool hasmain, istest, isrelease, isprinted;
};

typedef struct unit unit_t;

/* Make an object file, whose bytes the caller frees.  */
typedef void (*emit_t) (const unit_t *u, char **bytes, size_t *size);

/* Run the linker with these arguments.  */
typedef bool (*link_t) (const char *const *args, size_t n);

#ifdef __cplusplus
}
#endif

#endif /* LEM_H */
