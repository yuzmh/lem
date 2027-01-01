/* mir.h - Functions as blocks of statements, and functions with known types.

   Part of the Melo project, under the MIT License.
   SPDX-License-Identifier: MIT.  */

#ifndef MELO_MIR_H
#define MELO_MIR_H

#include "item.h"

#ifdef __cplusplus
extern "C"
{
#endif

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
    uwide_t bits;
    type_t type;
    uint32_t a; /* The text or the bytes.  */
    uint8_t kind;
    bool isfar; /* It came from another function.  */
};

typedef struct constant constant_t;

enum
{
    c_bits,
    c_text, /* A &str.  */
    c_blob,
    c_static, /* The address of a static.  */
    c_fn,     /* The function A.  */
    c_table,  /* The address of the table A.  */
    c_at,     /* The address of the bytes A.  */
    c_asm     /* The instructions A.  */
};

struct local
{
    type_t type;
    sym_t name;
    uint32_t pos;
    node_t list; /* Of an index in a pattern: this, whose indices differ.  */
    bool ismut, isparam;
    bool isread;     /* The program names it somewhere.  */
    bool isborrowed; /* Something has its address.  */
    bool isapart;    /* It is moved in parts, so nobody drops it.  */
    bool islate;     /* It gets its first value after its declaration.  */
    bool isalias;    /* Its name stands for what it refers to.  */
    bool isvalue;    /* After `ssa`: it is set once and has no address.  */
};

typedef struct local local_t;

enum stmtkind
{
    s_none,
    s_use,     /* DST = A */
    s_bin,     /* DST = A op B */
    s_un,      /* DST = op A */
    s_cast,    /* DST = A as its type */
    s_ref,     /* DST = &PLACE, or &mut if OP is 1 */
    s_addr,    /* DST = the address of PLACE, as a pointer */
    s_len,     /* DST = the length behind the reference A */
    s_make,    /* DST = the parts in LIST; OP is the variant.  */
    s_fill,    /* DST = an array of A, or of anything if OP is 1 */
    s_tag,     /* DST = the number of the variant in PLACE */
    s_call,    /* DST = function INST (LIST).  Without INST it is the one in A,
                  or if OP is 1, number A in the table of the first value.  */
    s_offset,  /* DST = the pointer A plus B elements */
    s_check,   /* End the program unless A holds.  */
    s_bound,   /* End the program unless A < B.  */
    s_assume,  /* A is known to hold.  */
    s_drop,    /* Drop the value in PLACE, unless the flag A is 0.  */
    s_dead,    /* The end of the local in PLACE.  */
    s_tree,    /* DST = what OP makes of the trees or texts A and B.  */
    s_quote,   /* DST = a copy of the tree LIST[0] with these parts.  */
    s_atomic,  /* DST = what was in PLACE before OP with A and B.  LIST has the
                  order.  */
    s_asm,     /* DST = a tuple of what A makes of the values in LIST */
    s_compare, /* DST = less than 0, 0, or more, as the LIST bytes behind A are
                  less than those behind B, the same, or more.  */
    s_copy,    /* Move LIST values from behind A to behind B, or if OP is 1, set
                  LIST bytes behind B to A.  */
    s_math,    /* DST = the native function OP of the numbers A and B */
    s_does,    /* DST = what the native function OP does with A */
    s_lanes,   /* DST = the native function OP of all numbers in the arrays A, B
                  and LIST, or one number of them */
    s_phi      /* DST = one of LIST: pairs of a block and an operand.  */
};

enum atom
{
    at_load,
    at_store,
    at_swap,
    at_add,
    at_sub,
    at_and,
    at_or,
    at_xor,
    at_min,
    at_max,
    at_cas,
    at_fence,
    at_peek, /* These two are for the memory of a device, and not atomic.  */
    at_poke
};

enum order
{
    or_relaxed,
    or_acquire,
    or_release,
    or_acqrel,
    or_seqcst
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
    x_far,  /* The same, but it came from another function.  */
    x_checked
};

/* What the proofs know of a statement that is no check, for LLVM.  */
enum sure
{
    sure_nuw = 1,  /* It fits if all are read as numbers without a sign, */
    sure_nsw = 2,  /* or with one.  */
    sure_same = 4, /* The highest bit of both sides is the same, */
    sure_plus = 8, /* or that of all that it reads is 0.  */
    sure_some = 16 /* What it reads is not zero.  */
};

struct stmt
{
    uint8_t kind, op;
    uint8_t why : 4, check : 4;
    uint8_t sure; /* Bits of the enum above.  */
    uint32_t pos;
    uint32_t dst;   /* A place, or 0.  */
    uint32_t place; /* A second place, or 0.  */
    inst_t fn;      /* The function of a call or a drop.  */
    opnd_t a, b;
    uint32_t list; /* In `lists` of the function: the count comes first.  A sum
                      has what says that it fits, if that is known before.  */
};

typedef struct stmt stmt_t;
typedef vec (stmt_t) stmts_t;

enum endkind
{
    e_none,
    e_goto,
    e_if,
    e_return,
    e_yield, /* Give a value, and go on with TO, or drop all with TO[1].  */
    e_stop   /* Never reached.  */
};

/* What a macro can do with trees.  */
enum
{
    tr_ident,
    tr_text,
    tr_number,
    tr_error,
    tr_add,
    tr_name,
    tr_isenum,
    tr_count,
    tr_field,
    tr_type,
    tr_istext,
    tr_has,
    tr_said /* The text that a tree is.  */
};

/* What a program asks of LLVM for a loop.  */
struct hints
{
    uint8_t unroll, vector; /* How often, or 0.  255 is any.  */
};

struct block
{
    stmts_t stmts;
    nums_t from; /* The blocks before it, after `flow`.  */
    uint32_t to[2];
    opnd_t cond; /* Of an `if`, or after `ssa` what is returned, or 0.  */
    uint32_t idom, order;
    uint8_t end;
    bool isfirst;   /* Of a `yield`: only that before the body.  */
    uint32_t state; /* The number of a `yield`.  */
    uint8_t odds;   /* Of an `if`: 1 if the first way is likely, 2 the other. */
    struct hints hints; /* On the way back of a loop.  */
};

typedef struct block block_t;

/* How many blocks can follow the block B.  */
#define waysof(b)                                                              \
    ((b)->end == e_if || (b)->end == e_yield ? 2u : (b)->end == e_goto)

struct mir
{
    vec (local_t) locals; /* 0 is the result, then the parameters.  */
    vec (place_t) places;
    vec (proj_t) projs;
    vec (constant_t) constants;
    vec (block_t) blocks; /* 0 is none, and 1 the first.  */
    nums_t lists;
    nums_t order; /* Reachable blocks, each after what dominates it.  */
    struct program *program; /* What eval.c runs.  */
    uint32_t given; /* Of a generator: a local with all that it gave.  */
    bool haslinks;  /* Constants may have functions in them.  */
    bool issplit;   /* Fields are moved out of locals.  */
};

typedef struct mir mir_t;

/* Run what follows for the number X of each block of M that is reached, where a
   block comes before those that it leads to, but for loops.  */
#define eachblock(x, m)                                                        \
    for (uint32_t i_##x = 0, x;                                                \
         i_##x < (m)->order.n && (x = (m)->order.at[i_##x], true); i_##x++)

/* Run what follows for each statement S of the block B, which gets no more of
   them meanwhile.  */
#define eachstmt(s, b)                                                         \
    for (stmt_t *s = (b)->stmts.at, *end_##s = s + (b)->stmts.n; s < end_##s;  \
         s++)

/* Whether O is the value of a place.  */
#define hasplace(o) (kindof (o) == v_copy || kindof (o) == v_move)

/* Return whether a reference or a pointer is on the way to PLACE, from its step
   FROM on.  */
static inline bool
isoutside (const mir_t *m, uint32_t place, uint32_t from)
{
    const place_t *p = m->places.at + place;

    for (uint32_t i = from; i < p->n; i++)
        if (m->projs.at[p->first + i].kind == p_deref)
            return true;

    return false;
}

/* Leave out what nobody needs of M, and give all else new numbers in the same
   order.  `flow` has to know M.  */
void tidy (mir_t *m);

/* Return PLACE with the steps of MORE, from number FROM on, behind its own.  */
uint32_t behindplace (mir_t *m, uint32_t place, uint32_t more, uint32_t from);

/* Return whether A and B are the same place.  */
bool sameplace (const mir_t *m, uint32_t a, uint32_t b);

/* Return whether A and B, two places of one local, can have memory in common.
   Behind a reference in one field there can be another field.  */
static inline bool
overlap (const mir_t *m, uint32_t a, uint32_t b)
{
    const place_t *x = m->places.at + a, *y = m->places.at + b;

    for (uint32_t i = 0; i < x->n && i < y->n; i++)
    {
        proj_t p = m->projs.at[x->first + i], q = m->projs.at[y->first + i];

        if (p.kind == p_field && q.kind == p_field && p.a != q.a)
            return isoutside (m, a, i) || isoutside (m, b, i);

        if (p.kind != q.kind || p.a != q.a)
            return true;
    }

    return true;
}

/* Call SEE for each place that S reads, and for its lists.  All passes do this
   for all statements, so each has a copy that knows its SEE.  */
static inline __attribute__ ((always_inline)) void
eachopnd (mir_t *m, stmt_t *s, void (*see) (mir_t *, opnd_t *, void *),
          void *data)
{
    see (m, &s->a, data);
    see (m, &s->b, data);

    if (!s->list)
        return;

    uint32_t n = m->lists.at[s->list], first = 1, by = 1;

    /* A quotation has names between its values, and a phi has blocks.  */
    if (s->kind == s_quote)
        first = 3, by = 2;
    else if (s->kind == s_phi)
        first = 2, by = 2;

    for (uint32_t i = first; i <= n; i += by)
    {
        /* SEE may add lists, which moves all of them.  */
        opnd_t o = m->lists.at[s->list + i];

        see (m, &o, data);
        m->lists.at[s->list + i] = o;
    }
}

/* Return the local that O reads if this is a value, or 0.  */
static inline uint32_t
valuein (const mir_t *m, opnd_t o)
{
    if (!hasplace (o))
        return 0;

    const place_t *p = m->places.at + indexof (o);

    return !p->n && m->locals.at[p->local].isvalue ? p->local : 0;
}

/* Return whether block A dominates B.  */
static inline bool
dominates (const mir_t *m, uint32_t a, uint32_t b)
{
    while (m->blocks.at[b].order > m->blocks.at[a].order)
        b = m->blocks.at[b].idom;

    return a == b;
}

/* Sets of numbers, as the bits of words.  */

static inline bool
has (const uint64_t *set, uint32_t i)
{
    return set[i / 64] >> i % 64 & 1;
}

static inline void
put1 (uint64_t *set, uint32_t i)
{
    set[i / 64] |= UINT64_C (1) << i % 64;
}

static inline void
cut (uint64_t *set, uint32_t i)
{
    set[i / 64] &= ~(UINT64_C (1) << i % 64);
}

/* Add the set FROM of W words to TO, and return whether something is new.  */
static inline bool
unite (uint64_t *to, const uint64_t *from, size_t w)
{
    uint64_t more = 0;

    for (size_t i = 0; i < w; i++)
    {
        more |= from[i] & ~to[i];
        to[i] |= from[i];
    }

    return more;
}

/* What a function may do.  */
enum effect
{
    ef_panic = 1,
    ef_alloc = 2,
    ef_write = 4, /* Change memory that is not its own.  */
    ef_other = 8, /* Anything else, in a function of another language.  */
    ef_read = 16, /* Read memory that is not its own.  */
    ef_all = 31
};

enum
{
    st_new,
    st_made, /* It has MIR, and nothing is checked.  */
    st_work,
    st_owned, /* Its moves and borrows are checked.  */
    st_done,
    st_bad
};

/* Whether callers of a function know what it does with loans.  */
enum
{
    su_none,
    su_open, /* It has MIR that tells.  */
    su_known
};

/* Whether callers get a copy of a function.  */
enum
{
    in_any, /* As it seems best.  */
    in_hint,
    in_always,
    in_never
};

/* What the body of a function is.  */
enum
{
    i_declared, /* That of DECL.  */
    i_glue,     /* The end of a GLUE.  */
    i_calls,    /* It only checks what the function CALLS asks for.  */
    i_object,   /* It calls the function in the OBJECT that its first parameter
                   points to.  */
    i_expr      /* The value EXPR in ENV.  */
};

struct inst
{
    const char *name;
    const char *symbol; /* For the linker, once it is in a unit.  */
    mir_t *mir;
    mir_t *small;        /* A copy for those that call it, if it is small.  */
    const char *kept[2]; /* Where both are in the file of a library.  */
    melokey_t key;
    /* What a caller has to know of loans, as sets of parameters.  Two sets
       belong together: the parameters themselves, and only what is behind them.
     */
    uint64_t lends[2]; /* What the result may borrow from.  */
    list_t stores; /* What gets stored: a parameter whose memory gets loans, and
                      the halves of the two sets where they come from.  */
    decl_t decl;
    env_t env;
    type_t self;
    list_t args;
    list_t params;
    type_t result;

    /* As FORM says.  */
    union
    {
        type_t glue;
        inst_t calls;
        type_t object;
        node_t expr;
    };

    uint32_t unit;
    uint32_t maker; /* Of a generator, or 0.  */
    uint32_t pos;   /* Where the first one that wants it is.  */
    uint8_t form;
    uint8_t state;
    uint8_t summary; /* Whether LENDS and STORES are known.  */
    uint8_t effects;
    uint8_t part; /* Which function of its generator this is.  */
    uint8_t inlining;

    bool isextern : 1;
    bool isnamed : 1;  /* Its name is for the linker, and as in C.  */
    bool isweak : 1;   /* Another one may replace it.  */
    bool isfun : 1;    /* It is that of a closure.  */
    bool istaken : 1;  /* Something has its address.  */
    bool isused : 1;   /* It runs in the program, and not only in melo.  */
    bool isshared : 1; /* Other units call it.  */
    bool istried : 1;  /* Only a trial wanted it so far.  */
    bool isbetter : 1; /* `improve` has run.  */
};

typedef struct inst instinfo_t;

extern table (instinfo_t) insts;

#define F(i) (insts.at + (i))

/* The functions of a generator.  */
enum
{
    g_make, /* Puts the parameters into a new one.  */
    g_body, /* What the program has, only for checks.  */
    g_next
};

/* A generator: what a function with `yield` makes.  */
struct maker
{
    inst_t make, body, next;
    type_t type, of;         /* The generator, and what it gives.  */
    uint32_t *fields;        /* The field for each local of the body, or 0.  */
    uint32_t nlocals, count; /* Of the locals, and of `yield`.  */
    bool isdrop;             /* Something in it has to be dropped.  */
};

extern table (struct maker) gens;

/* Find the FIELDS of generator number I.  */
void layoutgen (uint32_t i, list_t *fields);

/* Make the MIR of I, which goes on with generator NUMBER, or drops it.  */
void makestep (inst_t i, uint32_t number, bool isdrop);

/* Return the function that goes on with the generator T.  */
inst_t nextof (type_t t);

/* Return the body of I, or the copy for those that call it.  They are read now
   if they come from the file of a library.  */
mir_t *mirof (inst_t i);
mir_t *smallof (inst_t i);

/* Write or read where a body is, which can be NULL.  The body itself goes to
   the end of the file.  Reading notes its place in KEPT.  */
void walkmir (struct store *w, mir_t **body, const char **kept);

/* The file that KEPT is in.  */
extern const char *keptfile;

/* The standard casks are read for such a file, which builds use as well.  */
extern bool ismakinglib;

/* Write or read the bytes at AT, which are a T, and all that they refer to.  */
void walkbytesof (struct store *w, type_t t, void *at);

/* Write or read the closures.  */
void walkfuns (struct store *w);

/* Make the functions of libraries again, as their allocator is another one.  */
void forgetlib (void);

/* Bytes that the compiler computed.  */
struct blob
{
    const void *at;
    uint64_t size;
    uint32_t align;
    type_t type;
};

typedef struct blob blob_t;

extern table (blob_t) blobs;

/* Instructions of the processor, and their registers.  One called `any` is
   chosen by LLVM.  */
struct assembly
{
    sym_t text;
    nums_t in, out;
    nums_t ties;  /* For each of IN: the number of the same one in OUT + 1.  */
    nums_t order; /* What `{0}`, `{1}` and so on are: one of IN * 2, or one of
                     OUT * 2 + 1.  */
    list_t clobbers;
};

typedef struct assembly asm_t;

extern table (asm_t) asms;

/* The functions of a type for a trait, for objects.  */
struct table
{
    type_t type;
    type_t as;  /* The type dyn Trait.  */
    list_t all; /* Functions, or 0 for those that no object has.  */
    inst_t end; /* What drops a value of the type, or 0.  */
};

/* What a table has before its functions: that for the end, the size and the
   alignment.  */
#define tablehead 3

typedef struct table table_t;

extern table (table_t) tables;

/* An address in the bytes of a T, that of a value or of a function.  */
struct addr
{
    uint64_t at;
    type_t type; /* Of what is there, or 0 for a function.  */
    const void *to;
    uint32_t table; /* Of an object.  */
    inst_t fn;
};

typedef struct addr addr_t;
typedef vec (addr_t) addrs_t;

/* Add all addresses in the T at AT, which begins at BASE, to LINKS.  */
void findaddrs (type_t t, const void *at, uint64_t base, addrs_t *addrs);

/* Add all functions that M calls or takes to LIST.  */
void callees (mir_t *m, nums_t *list);

/* Return the type that the step X from a T leads to.  */
type_t steptype (type_t t, proj_t x);

/* The step I of a place, from something of the type T, which without conditions
   is an ON.  */
struct pace
{
    uint32_t i;
    proj_t step;
    type_t t;
    const typeinfo_t *on;
};

/* Go to the step X->i of PLACE, and return whether there is one.  */
static inline bool
stepat (const mir_t *m, uint32_t place, struct pace *x)
{
    const place_t *p = m->places.at + place;

    x->t = x->i ? steptype (x->t, x->step) : m->locals.at[p->local].type;
    x->on = T (baseof (x->t));

    if (x->i == p->n)
        return false;

    x->step = m->projs.at[p->first + x->i];

    return true;
}

/* Run what follows for each step X of PLACE in M.  */
#define eachstep(x, m, place)                                                  \
    for (struct pace x = { 0 }; stepat (m, place, &x); x.i++)

/* Return the function D for these types, with known parameters.  */
inst_t instof (decl_t d, type_t self, list_t args);

/* Return whether references in the result of I are only in values whose type is
   in its <>, as the T in `Option<T>`.  Then they are none to its own memory. */
bool onlygiven (inst_t i);

/* Return the function that drops T.  It gets a pointer.  */
inst_t glueof (type_t t);

/* Return whether I is a function of C that takes more than it names.  */
bool isvarying (inst_t i);

/* Run the last passes on I, whose borrows are checked, or on all of these with
   all threads.  */
void complete (inst_t i);

/* Make M better with what does not matter for the proofs.  */
void improve (mir_t *m);
void completeall (void);

/* Do all work up to STATE for function I, or leave if it has an error.  */
void ensure (inst_t i, uint8_t state);

/* Return a function that calls `main`, the instance I, and returns 1 if that
   fails, or 0 if it cannot.  */
inst_t triedmain (inst_t i);

/* Make the MIR of I.  */
void generate (inst_t i);

/* Copy all lists of FROM to TO, a new function.  */
void copymir (mir_t *to, const mir_t *from);

/* Return a blob with the value of N, a T in the environment E.  */
uint32_t blobof (node_t n, type_t t, const env_t *e);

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

/* Find the order of the blocks, and which dominates which.  */
void flow (mir_t *m);

#ifdef __cplusplus
}
#endif

#endif /* MELO_MIR_H */
