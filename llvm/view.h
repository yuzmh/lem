/* view.h - What the compiler in Melo shows of a program.

   Part of the Melo project, under the MIT License.
   SPDX-License-Identifier: MIT

   It has the same names as melo.h, but these are only views: the lists are
   those of the compiler itself, which src/unit/view.me describes in the same
   order. Nobody changes anything as long as LLVM is at work.  */

#ifndef MELO_VIEW_H
#define MELO_VIEW_H

#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <string>

#include "llvm/ADT/SmallVector.h"
#include "llvm/Support/StringSaver.h"

#include "ids.h"

typedef __int128 wide_t;
typedef unsigned __int128 uwide_t;
typedef uint32_t sym_t, node_t, list_t, type_t, decl_t, inst_t, opnd_t;

/* A `Vec` of the compiler, and a slice.  */
template <typename T> struct vec
{
    T *at;
    size_t n, size;
};

template <typename T> struct row
{
    T *at;
    size_t n;
};

typedef vec<uint32_t> nums_t;
typedef vec<const char> chars_t;

/* clang-format off */
#define one(name, number) name = number,
enum op { opids (one) };
enum kind { typeids (one) };
enum operand { operandids (one) };
enum projkind { stepids (one) };
enum stmtkind { stmtids (one) };
enum endkind { endids (one) };
enum native { nativeids (one) };
enum level { levelids (one) };
enum lto { ltoids (one) };
enum output { outputids (one) };
enum word { wordids (one) };
enum role { roleids (one) };
#undef one
/* clang-format on */

/* Statements of the kind `s_atomic` have the function of the compiler.  */
enum atom
{
    at_load = q_load,
    at_store = q_store,
    at_swap = q_swap,
    at_min = q_min_at,
    at_cas = q_cas,
    at_fence = q_fence,
    at_peek = q_peek,
    at_poke = q_poke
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
    y_bound
};

enum check
{
    x_never,
    x_open,
    x_far,
    x_checked
};

enum sure
{
    sure_nuw = 1,
    sure_nsw = 2,
    sure_same = 4,
    sure_plus = 8,
    sure_some = 16
};

enum effect
{
    ef_panic = 1,
    ef_alloc = 2,
    ef_write = 4,
    ef_other = 8,
    ef_read = 16
};

enum inlining
{
    in_any,
    in_hint,
    in_always,
    in_never
};

/* Which function of a generator it is.  */
enum
{
    g_make,
    g_body,
    g_next
};

enum run
{
    run_main,
    run_test,
    run_bench
};

enum format
{
    f_elf,
    f_coff,
    f_macho,
    f_wasm,
    f_xcoff,
    f_goff
};

enum elf
{
    em_aarch64 = 183,
    em_riscv = 243
};

enum constkind
{
    c_bits,
    c_text,
    c_blob,
    c_static,
    c_fn,
    c_table,
    c_at,
    c_asm
};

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
    ty_f128
};

#define isunsized(kind) ((kind) >= t_slice && (kind) <= t_dyn)

struct typeinfo_t
{
    uint8_t kind, state, bits, borrows, stores, keeps, depth;
    bool ismut, isopen, issigned;
    uint16_t feats;
    bool iscopy, isdrop, hasref, hasatomic, haslink, ispacked, isown, isready;
    uint8_t tag;
    uint16_t align;
    type_t of;
    uint64_t value, size, hash;
    list_t numbers;
    uint32_t tagat, niche;
    decl_t decl;
    list_t args, fields, places;
};

struct niche_t
{
    type_t as;
    uint32_t big;
    uint64_t first, count;
};

struct feats_t
{
    uint16_t on, locked;
    bool isquiet;
};

struct env_t
{
    decl_t home;
    type_t self;
    list_t names, args;
    feats_t feats;
    decl_t of;
};

struct declinfo_t
{
    uint8_t form, state, native;
    bool ispub, isextern, isnamed, ismany, ischoice, isblock, isfolder, iscopy;
    uint16_t nimpl, nhead;
    feats_t feats;
    sym_t name;
    node_t node;
    decl_t mod;
    node_t impl;
    decl_t implmod, of;
    list_t attrs, generics;
    decl_t next;
    list_t choice;
    decl_t trait, from;
    type_t type;
    uint32_t blob;
    uint64_t hash;
};

struct proj_t
{
    uint8_t kind;
    uint32_t a;
};

struct place_t
{
    uint32_t local;
    type_t type;
    uint32_t first, n;
};

struct constant_t
{
    uwide_t bits;
    type_t type;
    uint32_t a;
    uint8_t kind;
    bool isfar;
};

struct local_t
{
    type_t type;
    sym_t name;
    uint32_t pos;
    node_t list;
    bool ismut, isparam, isread, isborrowed, isapart, islate, isalias, isvalue;
};

struct stmt_t
{
    uint8_t kind, op, why;
    uint8_t check : 2, sure : 6;
    uint32_t pos, dst, place;
    inst_t fn;
    opnd_t a, b;
    uint32_t list;
};

struct block_t
{
    vec<const stmt_t> stmts;
    nums_t from;
    uint32_t to[2];
    opnd_t cond;
    uint32_t idom, order, state;
    uint8_t end;
    bool isfirst;
    uint8_t odds;

    struct
    {
        uint8_t unroll, vector;
    } hints;
};

struct mir_t
{
    vec<const local_t> locals;
    vec<const place_t> places;
    vec<const proj_t> projs;
    vec<const constant_t> constants;
    vec<const block_t> blocks;
    nums_t lists, order;
    uint32_t given;
    bool haslinks, issplit;
};

/* Texts of the compiler have no zero at their end, so each thread copies those
   that it needs.  An empty one is none.  */
const char *saved (llvm::StringRef text);

struct text_t
{
    const char *at;
    size_t n, size;

    operator const char *() const
    {
        return n ? saved (llvm::StringRef (at, n)) : nullptr;
    }
};

/* An `Option` of a `Box`.  */
template <typename T> struct held
{
    const T *at;
    uint8_t isnone;

    operator const T *() const
    {
        return isnone ? nullptr : at;
    }
};

struct instinfo_t
{
    text_t name, symbol;
    held<mir_t> mir;
    held<void> program, small;
    uint64_t lends[2];
    list_t stores;
    decl_t decl;
    env_t env;
    type_t self;
    list_t args, params;
    type_t result;
    uint32_t what, unit, maker, pos;
    uint8_t form, state, summary, effects, part, inlining;
    bool isextern, isnamed, isweak, isfun, istaken, isused, isshared, istried;
};

struct file_t
{
    text_t path;
    vec<const char> text;
    vec<const void> tokens[5];
    uint32_t base;
    bool isextern;
};

struct blob_t
{
    const void *at;
    size_t words, room;
    uint64_t size;
    uint32_t align;
    type_t type;
};

struct asm_t
{
    sym_t text;
    nums_t in, out, ties, order;
    list_t clobbers;
};

struct table_t
{
    type_t type, as;
    list_t all;
    inst_t end;
};

#define tablehead 3

/* An address in the bytes of a T, that of a value or of a function.  */
struct addr_t
{
    uint64_t at;
    type_t type;
    inst_t fn;
    const void *to;
    uint32_t table;
};

struct target_t
{
    const char *name, *triple, *arch, *part, *cpu, *features, *calls;
    uint8_t format, word, atomic, results;
    uint16_t object;
    bool isbig, isx86, hasroot, haslibc, isunix, iswindows, iswasi, isbare;
};

struct machine_t
{
    const char *cpu, *tune, *with, *without, *abi, *floats, *code, *reloc;
    const char *guard, *canary, *frame, *redzone, *unwind, *align, *vector;
    const char *fuse, *llvm, *triple, *stack, *icf;
};

struct options_t
{
    uint8_t level, lto, output, run;
    bool isdebug;
};

struct mark_t
{
    text_t name;
    uint32_t at, size, n;
};

struct texts_t
{
    vec<const mark_t> marks;
    chars_t data;
};

struct unit_t
{
    const inst_t *own, *seen;
    uint32_t nown, nseen;
    const inst_t *roots;
    uint32_t nroots;
    bool hasmain;
    const texts_t *texts;
};

typedef void put_t (void *to, const char *at, size_t n);

/* What LLVM needs to know of a processor.  */
struct cpu_t
{
    target_t target;
    machine_t machine;
};

/* All that LLVM gets to see, and functions for the rest.  */
struct view
{
    const void *world;
    cpu_t cpu;
    options_t options;

    row<const typeinfo_t> types;
    row<const niche_t> niches;
    row<const declinfo_t> decls;
    row<const instinfo_t> insts;
    row<const blob_t> blobs;
    row<const asm_t> asms;
    row<const table_t> tables;
    row<const file_t> files;
    const uint32_t *lists;
    inst_t panic; /* The function that ends the program, or 0.  */
    decl_t args;  /* The static for the arguments of the program, or 0.  */

    /* These give a text to PUT.  */
    void (*word) (const void *w, sym_t name, void *to, put_t *put);
    void (*typetext) (const void *w, type_t t, void *to, put_t *put);
    void (*mangled) (uint32_t kind, const char *name, size_t n, void *to,
                     put_t *put);
    void (*declpath) (const void *w, decl_t d, void *to, put_t *put);
    void (*partname) (const void *w, type_t t, uint32_t v, uint32_t i, void *to,
                      put_t *put);

    /* The attribute NAME, and the name that is its argument I, or 0.  */
    node_t (*attrof) (const void *w, list_t attrs, uint32_t name);
    sym_t (*attrarg) (const void *w, node_t a, uint32_t i);

    void (*limitsof) (const void *w, type_t t, wide_t *low, wide_t *high);
    void (*findaddrs) (const void *w, type_t t, const void *at, void *to,
                       void (*add) (void *to, const addr_t *l));
    uint32_t (*fileat) (const void *w, uint32_t pos, uint32_t *line,
                        uint32_t *column);
    uint32_t (*posof) (const void *w, decl_t d);
    uint32_t (*isvariable) (const void *w, decl_t d);
    uint32_t (*isvarying) (const void *w, inst_t i);
};

extern const view *now;

/* The same as in the view.  */
extern target_t target;
extern machine_t machine;
extern options_t options;
extern row<const typeinfo_t> types;
extern row<const niche_t> niches;
extern row<const declinfo_t> decls;
extern row<const instinfo_t> insts;
extern row<const blob_t> blobs;
extern row<const asm_t> asms;
extern row<const table_t> tables;

#define T(t) (types.at + (t))
#define D(d) (decls.at + (d))
#define countof(list) (now->lists[list])
#define itemof(list, i) (now->lists[(list) + 1 + (i)])
#define kindof(o) ((o) >> 30)
#define indexof(o) ((o) & 0x3fffffff)
#define paired(a, b) ((uint64_t)(a) << 32 | (b))

#define each(x, list)                                                          \
    for (uint32_t i_##x = 0, x;                                                \
         i_##x < countof (list) && (x = itemof (list, i_##x), (void)x, true);  \
         i_##x++)

#define eachblock(x, m)                                                        \
    for (uint32_t i_##x = 0, x;                                                \
         i_##x < (m)->order.n && (x = (m)->order.at[i_##x], true); i_##x++)

#define eachstmt(s, b)                                                         \
    for (const stmt_t *s = (b)->stmts.at, *end_##s = s + (b)->stmts.n;         \
         s < end_##s; s++)

/* All layouts are known by now.  */
inline const typeinfo_t *
layout (type_t t)
{
    return T (t);
}

/* Refinements are as the type below them.  */
inline type_t
baseof (type_t t)
{
    while (T (t)->kind == t_refine || T (t)->isopen)
        t = T (t)->of;

    return t;
}

inline bool
isscalar (type_t t)
{
    uint8_t kind = T (baseof (t))->kind;

    return kind >= t_bool && kind <= t_fn;
}

inline bool
isfat (type_t t)
{
    const typeinfo_t *x = T (baseof (t));

    return (x->kind == t_ref || x->kind == t_ptr)
           && isunsized (T (x->of)->kind);
}

inline type_t
opndtype (const mir_t *m, opnd_t o)
{
    return kindof (o) == v_none    ? (type_t)ty_unit
           : kindof (o) == v_const ? m->constants.at[indexof (o)].type
                                   : m->places.at[indexof (o)].type;
}

inline wide_t
typemax (type_t t)
{
    unsigned bits = T (t)->bits - T (t)->issigned;

    return bits >= 127 ? (wide_t)(~(uwide_t)0 >> 1) : ((wide_t)1 << bits) - 1;
}

inline wide_t
typemin (type_t t)
{
    return T (t)->issigned ? -typemax (t) - 1 : 0;
}

/* The type that carries the number of the variant.  */
inline type_t
tagof (type_t t)
{
    return T (t)->tag;
}

/* Set IS to what stands for the variant V of T.  Return whether something does.
 */
inline bool
tagfor (type_t t, uint32_t v, uint64_t *is)
{
    const typeinfo_t *x = T (t);
    const niche_t *s = niches.at + x->niche;

    *is = x->niche ? s->first + v - (v > s->big) : itemof (x->numbers, v);

    return !x->niche || v != s->big;
}

/* The most bytes that something has, and something behind a reference.  */
#define mostsize ((uint64_t)INT64_MAX >> (64 - 8 * target.word))
#define mostmemory (target.word == 8 ? (uint64_t)1 << 56 : mostsize)

/* Return what a function F of the compiler tells.  */
template <typename F, typename... Args>
const char *
told (F f, Args... args)
{
    std::string all;

    f (args..., &all, [] (void *to, const char *at, size_t n)
       { static_cast<std::string *> (to)->append (at, n); });

    return saved (all);
}

#define textof(name) told (now->word, now->world, name)
#define typetext(t) told (now->typetext, now->world, t)
#define declpath(d) told (now->declpath, now->world, d)
#define partname(t, v, i) told (now->partname, now->world, t, v, i)
#define attrof(attrs, name) (now->attrof (now->world, attrs, name))
#define limitsof(t, low, high) now->limitsof (now->world, t, low, high)
#define isvariable(d) (now->isvariable (now->world, d) != 0)

/* Return how long the text NAME is, which can have zeros in it.  */
inline size_t
lenof (sym_t name)
{
    size_t size = 0;

    now->word (now->world, name, &size, [] (void *to, const char *, size_t n)
               { *static_cast<size_t *> (to) += n; });

    return size;
}

inline const char *
mangled (char kind, llvm::StringRef name)
{
    return told (now->mangled, kind, name.data (), name.size ());
}

inline const char *
mangled (char kind, const text_t &name)
{
    return mangled (kind, llvm::StringRef (name.at, name.n));
}

/* Where POS is, which is no position with 0.  */
inline const file_t *
fileat (uint32_t pos, uint32_t *line, uint32_t *column)
{
    return now->files.at + now->fileat (now->world, pos, line, column);
}

#define posof(d) (now->posof (now->world, d))

/* The function that ends the program, and the static with its arguments.  */
#define roleof(r) ((r) == r_panic ? now->panic : now->args)
#define instof(d, self, args) (d)
#define isvarying(i) (now->isvarying (now->world, i) != 0)

/* All addresses in the T at AT.  */
struct addrs_t
{
    llvm::SmallVector<addr_t, 4> all;
    const addr_t *at;
    uint32_t n;
};

inline void
findaddrs (type_t t, const void *at, uint64_t, addrs_t *to)
{
    now->findaddrs (now->world, t, at, to, [] (void *to, const addr_t *l)
                    { static_cast<addrs_t *> (to)->all.push_back (*l); });
    to->at = to->all.data ();
    to->n = to->all.size ();
}

#define vecdrop(x) ((void)(x))

/* Call F for each operand that S reads.  */
template <typename F>
void
eachopnd (const mir_t *m, const stmt_t *s, F f, void *data)
{
    const uint32_t *list = m->lists.at + s->list;
    uint32_t first = s->kind == s_quote || s->kind == s_phi ? 2 : 1;
    uint32_t by = s->kind == s_phi ? 2 : 1;

    f (const_cast<mir_t *> (m), const_cast<opnd_t *> (&s->a), data);
    f (const_cast<mir_t *> (m), const_cast<opnd_t *> (&s->b), data);

    for (uint32_t i = first; s->list && i <= *list; i += by)
        f (const_cast<mir_t *> (m), const_cast<opnd_t *> (list + i), data);
}

/* Return how many numbers the array T has, and set OF to their type, or 0 if it
   is no such array.  */
uint32_t lanesof (type_t t, type_t *of);

/* Turn the bytes of each number in the T at AT.  */
void turn (type_t t, char *at);

bool thisfolder (char *to, size_t size);
const char *attrarg (node_t a, uint32_t i);
const char *attrtext (list_t attrs, uint32_t name);
bool haspointerat (type_t t, uint64_t at);
const char *lastname (const char *name);
std::string llvmoptions ();

__attribute__ ((format (printf, 1, 2))) const char *print (const char *format,
                                                           ...);
[[noreturn]] __attribute__ ((format (printf, 1, 2))) void
die (const char *format, ...);

inline bool
says (const char *value, const char *text)
{
    return value && !strcmp (value, text);
}

#endif /* MELO_VIEW_H */
