/* gen.h - What gen.c and match.c share.

   Part of the LEM project, under the MIT License.
   SPDX-License-Identifier: MIT.  */

#ifndef LEM_GEN_H
#define LEM_GEN_H

#include "lem.h"

/* An operand with its type.  Values without bytes have no operand.  */
struct val
{
    opnd_t o;
    type_t t;
};

typedef struct val val_t;

/* A name that code can use.  */
struct var
{
    sym_t name;
    uint32_t mark, local;
};

struct loop
{
    uint32_t next, end; /* The blocks of `continue` and `break`.  */
    uint32_t depth;     /* The scopes outside of it.  */
    uint32_t result;    /* The local that `break` sets, or 0.  */
    type_t want;
    bool isloop, isleft;
};

/* The function in work.  */
struct gen
{
    struct gen *before;
    inst_t inst;
    mir_t *m;
    env_t env;
    uint32_t cur;     /* The block that grows.  */
    uint32_t granted; /* The unsafe capabilities here.  */
    uint32_t hidden;  /* Names before this belong to others.  */
    uint32_t at;      /* If this is not 0, statements get this position.  */
    uint8_t mode;     /* 1 in a check, and 2 in an assumption.  */
    uint8_t why;
    vec (struct var) vars;
    vec (struct loop) loops;
    nums_t owned;  /* The locals of all scopes.  */
    nums_t scopes; /* Pairs: where the locals and the names begin.  */
};

extern struct gen *g;

/* Add a statement to the current block.  It is valid until the next one.  */
stmt_t *put (uint8_t kind, uint32_t pos);

/* Return a new local that ends with the scope, or the place of a local.  */
uint32_t temp (type_t t, uint32_t pos);
uint32_t placeof (uint32_t local);

/* Return PLACE with one more step.  */
uint32_t stepto (uint32_t place, uint32_t kind, uint32_t a, type_t t);

/* Return a new place like PLACE.  */
uint32_t again (uint32_t place);
type_t placetype (uint32_t place);

/* Return the value in PLACE.  It is moved unless its type can be copied.  */
val_t loadfrom (uint32_t place, uint32_t pos);

/* Set PLACE, which has no value that must be dropped.  */
void storeto (uint32_t place, val_t v, uint32_t pos);

/* Return a new local with V.  */
uint32_t keep (val_t v, uint32_t pos);

/* Return a reference to PLACE.  */
val_t refto (uint32_t place, bool ismut, uint32_t pos);

/* Fail unless PLACE can change.  */
void needsmut (uint32_t place, uint32_t pos);

/* For each struct with an invariant around PLACE whose invariant reads this
   field: check it, or fail if PLACE is to be borrowed.  */
void guard (uint32_t place, bool isborrow, uint32_t pos);

/* Return A op B, which is a bool for comparisons.  */
val_t binary (op_t op, val_t a, val_t b, uint32_t pos);
val_t number (type_t t, uwide_t bits);

/* Return the value of N.  WANT is the type that would be best, or 0.  EXPRTO
   changes it to this type, or fails.  */
val_t expr (node_t n, type_t want);
val_t exprto (node_t n, type_t want);
val_t coerce (val_t v, type_t want, uint32_t pos);

/* Return the place that N names, or a new one with its value.  */
uint32_t place (node_t n);

/* Whether nobody can name PLACE later: it is a value in work.  */
bool istemp (uint32_t place);

/* Go to the block YES or NO.  */
void cond (node_t n, uint32_t yes, uint32_t no);
void branch (val_t v, uint32_t yes, uint32_t no);
void jump (uint32_t to);

/* Begin and end a scope.  LEAVESCOPES only drops what those from DEPTH on
   have.  */
void enter (void);
void leavescopes (uint32_t depth, uint32_t pos);
void quit (uint32_t pos);

/* Make NAME stand for LOCAL.  */
void bindname (sym_t name, uint32_t mark, uint32_t local);

/* Return the number of the variant that the path or the name N has in the enum
   T, or -1.  */
int variantof (node_t n, type_t t);

/* Patterns, in match.c.  */

/* Go to NO unless PLACE is like the pattern N.  */
void test (node_t n, uint32_t place, uint32_t no);

/* Set the names in N.  If ISMOVED, all that has no name is dropped.  */
void bindall (node_t n, uint32_t place, bool ismoved);

/* Return whether N takes a value that cannot be copied out of a T.  */
bool ismoving (node_t n, type_t t);

/* Return whether each value of the type of PLACE is like N.  */
bool iscertain (node_t n, type_t t);

/* Return the value of the match N.  */
val_t match (node_t n, type_t want);

#endif /* LEM_GEN_H */
