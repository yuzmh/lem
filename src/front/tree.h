/* tree.h - Tokens and trees.

   Part of the Melo project, under the MIT License.
   SPDX-License-Identifier: MIT.  */

#ifndef MELO_TREE_H
#define MELO_TREE_H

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
    k_yield,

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
    k_more,
    k_arrow,
    k_then,
    k_hash,
    k_dollar,
    k_try,
    k_at,
    k_label, /* 'name, before a loop or behind `break`.  */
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
    k_setshr,
    k_setaddw,
    k_setsubw,
    k_setmulw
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

/* Return where the block at TEXT ends, behind its `}`, or NULL if it does not
   end.  */
const char *skipblock (const char *text);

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

/* How each operator is written.  */
extern const char *const signs[];

/* The kinds of trees, with what their fields are: a tree (n), a list of trees
   (l), a name (s), the expansion that a name comes from (m), or something else
   (_).  A tree has no memory for others.  */
#define treekinds(x)                                                             \
    x (int, "__")       /* a place in `ints`, the type behind it */            \
    x (float, "__")     /* the text, the type */                               \
    x (text, "_")       /* the text */                                         \
    x (bool, "_")       /* 0 or 1 */                                           \
    x (name, "slnm")    /* the name, arguments <>, the path before it, mark */ \
    x (un, "n")         /* op */                                               \
    x (bin, "nn")       /* op */                                               \
    x (set, "nn")       /* op 0, or an operator plus 1 */                      \
    x (ref, "n")        /* op is 1 for &mut; as a type, too */                 \
    x (deref, "n")                                                             \
    x (cast, "nn")                                                             \
    x (call, "nl")                                                             \
    x (method, "nsll")  /* object, name, arguments, arguments <> */            \
    x (field, "ns")     /* object, name */                                     \
    x (index, "nn")                                                            \
    x (try, "n")                                                               \
    x (range, "nn")     /* op is 1 with the end */                             \
    x (new, "nl")       /* path, list of init; the last one has no name for    \
                           `..x` */                                            \
    x (init, "sn")      /* name, value or pattern */                           \
    x (tuple, "l")      /* also a type and a pattern */                        \
    x (array, "l")      /* also a pattern */                                   \
    x (repeat, "nn")    /* also the type [T; N] */                             \
    x (block, "lnl_")   /* statements, last value, attributes, its end;        \
                           op is 1 with items among the statements */          \
    x (if, "nnn")                                                              \
    x (is, "nn")        /* let pattern = value, as a condition */              \
    x (while, "nns")    /* the last one is a label */                          \
    x (loop, "ns")      /* op is 1 for a block that `break` can leave */       \
    x (for, "nnns")     /* pattern, values, body, label */                     \
    x (match, "nl")                                                            \
    x (arm, "nnn")      /* pattern, condition, value */                        \
    x (break, "ns")     /* value, label */                                     \
    x (continue, "s")                                                          \
    x (return, "n")                                                            \
    x (yield, "n")      /* a value; op is 1 for all of another one */       \
    x (closure, "lnn")  /* list of let, type or 0, body */                     \
    x (macro, "nl")     /* name!(arguments) */                                 \
    x (reg, "nn")       /* in("eax") x, only in asm! */                        \
    x (quote, "n")                                                             \
    x (splice, "_")     /* the expression behind $ */                          \
    x (items, "l")      /* what is not one tree, in a macro */                 \
    x (with, "ln")      /* attributes, tree */                                 \
    x (let, "nnnn")     /* pattern, type, value, block for all others */       \
    x (any, "")         /* the pattern _; op is 1 for .. in a list */          \
    x (bind, "sn_m")    /* a pattern: name @ another one, or only the name;    \
                           op is 1 for mut */                                  \
    x (part, "nl")      /* a pattern: variant (patterns) */                    \
    x (fields, "nl")    /* a pattern: path { list of init }; op is 1 for .. */ \
    x (alt, "l")        /* a pattern: a | b */                                 \
    x (ptr, "n")        /* the type *const T, or *mut T if op is 1 */          \
    x (slice, "n")      /* the type [T] */                                     \
    x (sign, "l")       /* the type fn(A) -> B, with B at the end */           \
    x (dyn, "n")        /* the type dyn Trait, or dyn fn(A) -> B; op is 1 for  \
                           dyn mut fn(A) -> B */                               \
    x (some, "l")       /* the type of a result with these bounds: impl A */   \
    x (attr, "sl")      /* name, arguments */                                  \
    x (param, "sn_m")   /* name, type; op is 1 for mut */                      \
    x (generic, "slnn") /* name, bounds, type of a value, or in the head of an \
                           impl what always stands there */                    \
    x (member, "snl")   /* name, type, attributes; op is 1 for pub */          \
    x (where, "nl")     /* type, bounds */                                     \
    x (variant, "slnl") /* name, members, number, attributes; op is 1 with     \
                           names */                                            \
    x (late, "____")    /* the body of a function that nobody has read; it     \
                           has room for the block */                           \
                                                                               \
    /* Items, whose last field has their attributes.  */                       \
    x (fn, "sllll")     /* name, <>, parameters, [result, body, list of where];\
                           op is 1 with `...` */                               \
    x (struct, "sll_l") /* name, <>, members */                                \
    x (enum, "sll_l")   /* name, <>, variants */                               \
    x (impl, "nnlll")   /* type, trait, items, list of where */                \
    x (trait, "sllll")  /* name, <>, items, the traits that it needs */        \
    x (type, "slnnl")   /* name, <>, type, condition; in a trait, op is 1 and  \
                           the bounds are in place of <> */                    \
    x (const, "snn_l")  /* name, type, value */                                \
    x (static, "snn_l") /* op is 1 for mut */                                  \
    x (use, "ns__l")    /* path, new name */                                   \
    x (mod, "sl__l")    /* name, items */                                      \
    x (extern, "l___l")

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
list_t parse (uint32_t f, list_t *attrs, bool islate);

/* Read the block N, the body of a function, if nobody has done so.  A program
   needs few functions of its casks, so `parse` skips all bodies with ISLATE. */
void readlate (node_t n);

/* A name in a quotation that is `$x`: the tree of the expression x.  */
#define isspliced(s) ((s) >> 31)
#define splicedname(n) ((n) | 1u << 31)

/* Return the name that N is, which can have <> but no path, or 0.  */
sym_t identof (node_t n);

/* Return whether IS holds for a tree right below N, where DATA is for it.  */
bool anypart (node_t n, bool (*is) (node_t, void *), void *data);

/* Return a copy of N for expansion MARK.  Each $x becomes a copy of the tree
   that SPLICE returns for the expression x.  */
node_t copytree (node_t n, uint32_t mark, node_t (*splice) (node_t, void *),
                 void *data);

/* Return the trees that N is made of, if it is not one, or only N.  */
list_t partsoftree (node_t n);

/* Return whether N is a name alone, without <> and a path before it.  */
bool isident (node_t n);

/* Return a list with the parts of A, and then those of B.  */
list_t concat (list_t a, list_t b);

/* Return whether N is `_`.  */
bool iswild (node_t n);

#ifdef __cplusplus
}
#endif

#endif /* MELO_TREE_H */
