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

#ifdef __cplusplus
}
#endif

#endif /* LEM_TREE_H */
