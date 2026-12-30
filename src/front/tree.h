/* tree.h - Tokens and trees.

   Part of the LEM project, under the MIT License.
   SPDX-License-Identifier: MIT.  */

#ifndef LEM_TREE_H
#define LEM_TREE_H

#include "base/base.h"

#ifdef __cplusplus
extern "C"
{
#endif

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
    k_cmp,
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
    o_cmp, /* Which of both is less, as an Ordering.  */
    o_both,
    o_either,
    o_not,
    o_neg
};

typedef enum op op_t;

/* The kinds of trees, with what their fields are: a tree (n), a list of trees
   (l), or something else (_).  A tree has no memory for others.  */
#define treekinds(x)                                                             \
    x (int, "__")       /* a place in `ints`, the type behind it */            \
    x (float, "__")     /* the text, the type */                               \
    x (text, "_")       /* the text */                                         \
    x (bool, "_")       /* 0 or 1 */                                           \
    x (name, "_ln_")    /* the name, arguments <>, the path before it, mark */ \
    x (un, "n")         /* op */                                               \
    x (bin, "nn")       /* op */                                               \
    x (set, "nn")       /* op 0, or an operator plus 1 */                      \
    x (ref, "n")        /* op is 1 for &mut; as a type, too */                 \
    x (deref, "n")                                                             \
    x (cast, "nn")                                                             \
    x (call, "nl")                                                             \
    x (method, "n_ll")  /* object, name, arguments, arguments <> */            \
    x (field, "n_")     /* object, name */                                     \
    x (index, "nn")                                                            \
    x (try, "n")                                                               \
    x (range, "nn")     /* op is 1 with the end */                             \
    x (new, "nl")       /* path, list of init */                               \
    x (init, "_n")      /* name, value or pattern */                           \
    x (tuple, "l")      /* also a type and a pattern */                        \
    x (array, "l")                                                             \
    x (repeat, "nn")    /* also the type [T; N] */                             \
    x (block, "lnl_")   /* statements, last value, attributes, its end */      \
    x (if, "nnn")                                                              \
    x (is, "nn")        /* let pattern = value, as a condition */              \
    x (while, "nn")                                                            \
    x (loop, "n")                                                              \
    x (for, "nnn")      /* pattern, values, body */                            \
    x (match, "nl")                                                            \
    x (arm, "nnn")      /* pattern, condition, value */                        \
    x (break, "n")                                                             \
    x (continue, "")                                                           \
    x (return, "n")                                                            \
    x (closure, "lnn")  /* list of let, type or 0, body */                     \
    x (macro, "nl")     /* name!(arguments) */                                 \
    x (reg, "nn")       /* in("eax") x, only in asm! */                        \
    x (quote, "n")                                                             \
    x (splice, "_")     /* $name */                                            \
    x (with, "ln")      /* attributes, tree */                                 \
    x (let, "nnn")      /* pattern, type, value */                             \
    x (do, "n")         /* an expression as a statement */                     \
    x (any, "")         /* the pattern _ */                                    \
    x (bind, "___m")    /* a pattern that is a name; op is 1 for mut */        \
    x (part, "nl")      /* a pattern: variant (patterns) */                    \
    x (fields, "nl")    /* a pattern: path { list of init }; op is 1 for .. */ \
    x (alt, "l")        /* a pattern: a | b */                                 \
    x (ptr, "n")        /* the type *const T, or *mut T if op is 1 */          \
    x (slice, "n")      /* the type [T] */                                     \
    x (sign, "l")       /* the type fn(A) -> B, with B at the end */           \
    x (dyn, "n")        /* the type dyn Trait */                               \
    x (attr, "_l")      /* name, arguments */                                  \
    x (param, "_n")     /* name, type; op is 1 for mut */                      \
    x (generic, "_ln")  /* name, bounds, type of a value */                    \
    x (member, "_nl")   /* name, type, attributes; op is 1 for pub */          \
    x (variant, "_lnl") /* name, members, number, attributes; op is 1 with     \
                           names */                                            \
                                                                               \
    /* Items, whose last field has their attributes.  */                       \
    x (fn, "_llt_")     /* name, <>, parameters, [result, body] */             \
    x (struct, "_ll__") /* name, <>, members */                                \
    x (enum, "_ll__")   /* name, <>, variants */                               \
    x (impl, "nnl__")   /* type, trait, functions */                           \
    x (trait, "_ll__")  /* name, <>, functions */                              \
    x (type, "_lnn_")   /* name, <>, type, condition */                        \
    x (const, "_nn__")  /* name, type, value */                                \
    x (static, "_nn__")                                                        \
    x (use, "n____")    /* path, new name */                                   \
    x (mod, "_l___")    /* name, items */                                      \
    x (extern, "l____")

enum tree
{
    n_none,
#define x(name, fields) n_##name,
    treekinds (x)
#undef x
};

/* A tree.  It takes 8 bytes, and 4 for each field that its kind has, and stands
   behind its parts: so a walk mostly reads what is in the cache already.  */
struct node
{
    uint8_t kind, op;
    bool ispub : 1, ismacro : 1, isconst : 1;
    uint32_t pos;
    uint32_t a, b, c;

    union
    {
        uint32_t d;
        uint32_t mark; /* Of a name: the expansion that it comes from.  */
    };

    uint32_t attrs; /* Of an item.  */
};

typedef struct node tree_t;

/* Trees are numbers of words in this table.  */
extern table (uint32_t) nodes;

#define N(n) ((tree_t *)(void *)(nodes.at + (n)))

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

#ifdef __cplusplus
}
#endif

#endif /* LEM_TREE_H */
