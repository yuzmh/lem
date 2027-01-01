/* gen.h - What the files of this folder share.

   Part of the Melo project, under the MIT License.
   SPDX-License-Identifier: MIT.  */

#ifndef MELO_GEN_H
#define MELO_GEN_H

#include "melo.h"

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
    sym_t label;
    bool isloop, isleft, isblock; /* `loop`, `break`, and only a block.  */
};

/* A call of `index`, which becomes one of `indexmut` if its place changes.  */
struct indexed
{
    uint32_t local;        /* It has the result.  */
    uint32_t block, first; /* The first statement of the call.  */
    uint32_t object;
    inst_t fn;     /* Or 0 for a part of a slice.  */
    uint32_t last; /* Of a slice: behind its last statement.  */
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
    uint32_t made;    /* The call of a macro that made this code, or 0.  */
    uint32_t at;      /* If this is not 0, statements get this position.  */
    uint8_t mode;     /* 1 in a check, and 2 in an assumption.  */
    uint8_t why;
    vec (struct var) vars;
    vec (struct loop) loops;
    nums_t watched;  /* What conditions of arms must not change.  */
    nums_t owned;    /* The locals of all scopes.  */
    nums_t scopes;   /* Pairs: where the locals and the names begin.  */
    struct fun *fun; /* The closure that this is, or NULL.  */
    node_t returned; /* The value of the `return` in work, or 0.  */
    node_t node;     /* The call or the name in work, or 0.  */
    vec (struct indexed) indexed; /* The calls of `index` so far.  */
    decl_t called;                /* The last function that it called.  */
    uint32_t tag;                 /* The tag that a `match` has read, or 0,  */
    uint32_t tagof;               /* and the place that it belongs to.  */
    uint32_t start; /* The block where the `match` began, or 0.  */
    uint8_t odds;   /* Hints for the next `if` or loop.  */
    uint8_t unroll, vector;
};

extern struct gen *g;

#define M (g->m)
#define pos_(n) (N (n)->pos)

/* What `inside` changes.  */
struct outside
{
    env_t env;
    uint32_t granted, hidden, nvars, at;
    uint8_t mode, why;
};

/* How many names there can be in <>.  */
#define mostnames 64

/* Values for parameters, or for the parts of a struct or a variant.  */
struct fit
{
    decl_t d; /* Whose names in <> are looked for.  */
    type_t self;
    uint32_t args[mostnames];
    type_t wish; /* The object that the result is for is called like this, */
    uint32_t wishof; /* and this one of the names is what is in it.  */
};

/* What a trial of the function in work found.  */
struct learning
{
    map_t known; /* The types of trees that do not tell them.  */
    map_t funs;  /* The types of the closures in the trial before.  */
    vec (struct open {
        node_t n;
        type_t t;
    }) open;                 /* Those of LATER.  */
    uint32_t nnew, nmissing; /* In this trial.  */
    uint32_t nfuns;          /* The closures so far.  */
    bool isasked, isprobing, isfinal;
    bool isdone; /* The statements in what failed have been tried.  */
};

extern struct learning *learning;

/* Note what the tree N is, and return this or 0.  The first question begins the
   trials.  */
void found (node_t n, uint32_t what);
uint32_t learned (node_t n);

/* Return what is known of N, or 0.  */
uint32_t knownof (node_t n);

/* Return T with what is known by now in place of what follows later, or 0 if
   something is still open.  */
type_t settled (type_t t);

/* Return whether nothing in T follows later.  */
bool isclear (type_t t);

/* The tree N has the type T, of which something follows later.  */
void later (node_t n, type_t t);

/* Let the later type T be AS.  */
void settle (type_t t, type_t as);

/* Return whether A and B are the same once what follows later in one is as in
   the other.  */
bool adapt (type_t a, type_t b);

/* Return whether A and B are the same, or can be in a trial.  */
bool isalike (type_t a, type_t b);

/* In a trial, run N, as a statement if V is NULL.  If it fails, try what is in
   it, and return false.  */
bool try_ (node_t n, type_t want, val_t *v);

/* Run the statement N, and return its value.  */
val_t statement (node_t n);

/* Make the function I once.  */
void bodyof (inst_t i);

/* Begin the function I, whose result is a T.  */
struct gen *begin (inst_t i, env_t e, type_t t);

/* Give all numbers without a type an end, now that all their uses are known. */
void closetypes (void);

/* Set the arguments of F that its type SELF and the list in <> tell.  */
void beginfit (struct fit *f, list_t explicit_, uint32_t pos);

/* Set the names in <> of D that the type T for the tree N tells.  ARGS has
   those that are known.  */
void infer (node_t n, type_t t, decl_t d, uint32_t *args);

/* Return the blob, or the value, of D, a constant in an impl, for the type T.
 */
uint32_t constvalue (decl_t d, type_t t);
val_t ownconst (decl_t d, type_t t, uint32_t pos);

/* Return the list of the arguments in <>, or fail if one is unknown.  */
list_t allknown (struct fit *f, uint32_t pos);

/* Return whether T has no bytes that a statement would have to move.  */
bool isempty (type_t t);

/* Return the constant A of KIND, which is a T.  */
val_t constantof (uint8_t kind, uint32_t a, type_t t);

/* Return whether V is a constant number below END.  */
bool isbelow (val_t v, uint64_t end);

/* Return a number at POS whose type is not known yet.  */
val_t opennumber (type_t t, uwide_t bits, uint32_t pos);

/* Return PLACE behind the reference that it has.  */
uint32_t deref (uint32_t place);

/* A loop over numbers, the present one of which is in the local AT.  */
struct count
{
    uint32_t at, head, end;
};

/* Begin a loop from FROM up to TO.  What follows is its body.  */
struct count countfrom (uint64_t from, uint64_t to, uint32_t pos);

/* End the body of the loop C.  */
void countnext (struct count c, uint32_t pos);

/* Drop the elements FROM to TO, which is not one of them, of the array in
   PLACE, one after another.  */
void dropsome (uint32_t place, uint64_t from, uint64_t to, uint32_t pos);

/* Return the place that the name of the local L stands for.  */
uint32_t namedby (uint32_t l);

/* Return V so that nothing that runs later changes it.  */
val_t hold (val_t v, uint32_t pos);

/* The same only if V is read through a reference.  What comes behind it can so
   change what the reference leads to.  */
val_t holdfar (val_t v, uint32_t pos);

/* Return a function that calls I and first checks what I asks for, or I if it
   asks for nothing.  */
inst_t guarded (inst_t i);

/* Return whether N only reads, so that its order does not matter.  */
bool isquiet (node_t n);

/* Return whether N is a number without a type.  */
bool isopen (node_t n);

/* Go on in a block that nothing reaches.  */
void stop (uint8_t end);

/* End the scope at END, but keep V, which is at POS.  */
val_t quitwith (val_t v, uint32_t pos, uint32_t end);

/* Return the local for the name N, or 0.  */
uint32_t findname (node_t n);

/* Return the item of the kind KIND that N names, if no variable has the name,
   or 0.  */
decl_t itemnamed (node_t n, uint8_t kind);

/* Let names mean what they do in E, until `back`.  Errors are those of POS, as
   whoever has to keep a condition is there.  */
struct outside inside (env_t e, uint8_t mode, uint8_t why, uint32_t pos);

void back (struct outside o);

/* Check or assume all conditions of the attribute NAME.  */
void requireall (list_t attrs, sym_t name);

/* Check or assume that LOCAL fits the refinement T.  */
void refined (type_t t, uint32_t local, uint8_t mode, uint32_t pos);

/* Return whether T is a struct with an invariant.  */
bool hasinv (type_t t);

/* Check or assume the invariant of the struct in PLACE.  */
void invariant (uint32_t place, uint8_t mode, uint32_t pos);

/* Add DST = A op B and return DST.  */
val_t operate (op_t op, val_t a, val_t b, type_t t, uint32_t pos);

/* End the program unless V holds, and say TEXT if that is not 0.  */
void ensurethat (val_t v, uint8_t why, opnd_t text, uint32_t pos);

/* Return OP for what is in PLACE and the tree RIGHT, or a value without a type
   if no function does this.  RIGHT is 0 if OP only has one side.  */
val_t overloaded (op_t op, uint32_t p, node_t right, type_t want, uint32_t pos);

/* Return the best type for N, the right side of OP, whose left one is a LEFT,
   or 0 if it can have another one.  */
type_t rightof (op_t op, node_t n, type_t left);

/* Return the value of the operator N.  */
val_t operator(node_t n, type_t want);

/* Return the negative of A, or its opposite.  */
val_t negate (node_t n, type_t want);

/* Return the value of N as another type.  */
val_t cast (node_t n);

/* Return the length of the array or the slice in PLACE.  */
val_t lengthof (uint32_t place, uint32_t pos);

/* Return the place of the static D, which is used at POS.  */
uint32_t staticplace (decl_t d, uint32_t pos);

/* Return PLACE behind all its references.  */
uint32_t derefall (uint32_t place);

/* Return the place that the `deref` of the type in PLACE gives, or 0 if it has
   none.  */
uint32_t through (uint32_t place, uint32_t pos);

/* Allow the unsafe capabilities SET here, if the attributes grant them.  */
void needscap (uint32_t set, const char *what, uint32_t pos);

/* The same for what the function D needs, when the program is DOING that.  */
void needsunsafe (decl_t d, const char *doing, uint32_t pos);

/* Fail if the item D is private here, or the field I of the struct D.  */
void needspublic (decl_t d, uint32_t pos);
void needsfield (decl_t d, uint32_t i, uint32_t pos);

/* Return a new T of the parts V.  VARIANT is that of an enum.  */
val_t make (type_t t, uint32_t variant, const val_t *v, uint32_t count,
            uint32_t pos);

/* The same for the local L.  */
void makein (uint32_t l, uint32_t variant, const val_t *v, uint32_t count,
             uint32_t pos);

/* Assembly, in cpu.c.  */
val_t assembly (list_t args, uint32_t pos);

/* Check the conditions and bounds of D, and with ISALL, the generic function D
   or those in the trait D, for what is wrong with all types, in once.c.  Of a
   constant for many types, this is its value.  */
void checkonce (decl_t d, bool isall);

/* Functions as values, in fun.c.  */

/* Return the types of the parameters of T and that of its result, or 0 if it
   cannot be called.  */
list_t signof (type_t t);

/* Return the value of the function D, where a WANT is best.  */
val_t funvalue (decl_t d, type_t self, list_t explicit_, type_t want,
                uint32_t pos);

/* Return the value of the closure N.  WANT has the types of its parameters and
   of its result as far as they are known, or is 0.  */
val_t closure (node_t n, list_t want, uint32_t pos);

/* Return whether N is a function whose types may follow from where it goes, and
   its value.  With ISITEM, a function with a name has a type of its own.  */
bool isfunction (node_t n);
val_t function (node_t n, list_t want, bool isitem);

/* Make the closure V a WANT, a type fn(...), if this is possible.  */
bool tofn (val_t *v, type_t want);

/* Make the reference V a WANT, a reference to an object, if it is one.  */
bool toobject (val_t *v, type_t want, uint32_t pos);

/* Return the local for the name N outside of this closure, or 0.  */
uint32_t outername (node_t n);

/* Make the owner V of a value a WANT, the same owner of an object, or return
   false if it cannot be one.  */
bool toowner (val_t *v, type_t want, uint32_t pos);

/* Return word I of the table of the object in PLACE.  */
val_t tableword (uint32_t place, uint32_t i, uint32_t pos);

/* Return the item of the trait that D, in an impl, stands for, or 0, and the
   environment of this item for the type SELF.  */
node_t intrait (decl_t d);
env_t signenv (decl_t d, type_t self);

/* End the object that the pointer AT leads to, as its table says.  */
void dropobject (val_t at, uint32_t pos);

/* Make the function I, which an object calls for something that is called.  */
void callthrough (inst_t i);

/* Call the value in PLACE, or the function NAME of the object in it.  */
val_t callvalue (uint32_t p, list_t args, uint32_t pos);
val_t callobject (uint32_t p, sym_t name, list_t args, uint32_t pos);

/* Bind the parameters PARAMS to LOCALS, or to the first ones without them.  */
void bindparams (list_t params, const uint32_t *locals);

/* Keep the values V of a call in LOCALS, and check what `pre` in ATTRS asks of
   these.  E tells what the names there mean, and PARAMS has those of V.  */
void askpre (env_t e, list_t attrs, list_t params, val_t *v, uint32_t *locals,
             uint32_t pos);

/* Call function I with the values V.  */
val_t callinst (inst_t i, val_t *v, uint32_t count, uint32_t pos);

/* Return the value of the function D of the compiler for its first type OF,
   with the values V.  */
val_t callnative (decl_t d, type_t of, type_t result, val_t *v, uint32_t pos);

/* Return V as a T of the same kind, which has room for it.  */
val_t castto (val_t v, type_t t, uint32_t pos);

/* Call D with the trees ARGS.  OBJECT is the place before the dot, or 0.  */
val_t call (decl_t d, type_t self, list_t explicit_, uint32_t object,
            list_t args, type_t want, uint32_t pos);

/* Return the value of the call N, or of a path without arguments.  LIST is
   what it gets, and ISNAMED tells whether these are fields.  */
val_t apply (node_t path, list_t list, bool iscall, bool isnamed, type_t want,
             uint32_t pos);

/* Return the value of `object.name (arguments)`.  */
val_t callmethod (node_t n, type_t want);

val_t quote (node_t n);

/* Return the trees of A and then those of B.  */
val_t jointrees (val_t a, val_t b, uint32_t pos);

/* Return the tree that a macro makes with the function NAME, such as `ident`,
   or a value with type 0.  */
val_t maketree (sym_t name, list_t args, uint32_t pos);

/* Return what the function NAME tells of the tree in the place AT.  */
val_t asktree (uint32_t at, sym_t name, list_t args, uint32_t pos);

/* Return the value of `name!(arguments)`.  */
val_t macro (node_t n, type_t want);

/* Declare the names of a let.  */
void let (node_t n);

/* Run what is behind the attributes of N.  If ISPLACE is not NULL, it gets a
   place if there is one.  */
val_t with (node_t n, type_t want, uint32_t *isplace);

val_t block (node_t n, type_t want);

val_t choose (node_t n, type_t want);

val_t whileloop (node_t n);

val_t endless (node_t n, type_t want);

val_t forloop (node_t n);

/* Leave a loop, or go on with it: the `break` or the `continue` N.  */
val_t leave_ (node_t n);

/* Stop before the body of a generator, whose parameters are there.  */
void firstyield (uint32_t pos);

/* Give the value of N to whoever runs the generator.  */
val_t yield (node_t n);

/* Return what the generator in OBJECT gives next.  */
val_t callnext (uint32_t object, uint32_t pos);

/* Leave the function with V.  */
void leavewith (val_t v, uint32_t pos);

/* Return what the first variant of N has, or leave with its second one.  */
val_t attempt (node_t n);

/* Assign.  */
val_t set (node_t n);

/* Return the attribute `try` of the enum T, or 0.  */
node_t tryof (type_t t);

/* Forget the function in work.  */
void finish (void);

/* Add a statement to the current block.  It is valid until the next one.  */
stmt_t *put (uint8_t kind, uint32_t pos);

/* Add the statement S to the current block.  */
void add (stmt_t s, uint32_t pos);

/* Add the call S, whose result is a T, and return the local for it, or 0.  */
uint32_t addcall (stmt_t s, type_t t, uint32_t pos);

/* Return whether TAG is the number of variant V of the enum T.  */
val_t isvariant (val_t tag, type_t t, uint32_t v, uint32_t pos);

/* Add the statement S, whose result is a new T, and return that.  */
val_t give (stmt_t s, type_t t, uint32_t pos);

/* Return V, which `give` made, as a value that is given away.  */
static inline val_t
moved (val_t v)
{
    v.o = opnd (v_move, indexof (v.o));

    return v;
}

/* Return the number of the variant that the enum T in PLACE has.  */
val_t readtagof (uint32_t place, type_t t, uint32_t pos);

/* Return a list of the operands of V, with their count first.  */
uint32_t operands (const val_t *v, uint32_t count);

/* Return how many of the COUNT values AT, which run in turns, stand before one
   that can change something.  They have to be held.  */
uint32_t early (const node_t *at, uint32_t count);

/* Return a new local that ends with the scope, or the place of a local.  */
uint32_t temp (type_t t, uint32_t pos);

/* Add a parameter without a name.  */
void addparam (type_t t);
uint32_t placeof (uint32_t local);

/* Return PLACE with one more step.  */
uint32_t stepto (uint32_t place, uint32_t kind, uint32_t a, type_t t);

/* Return a new place like PLACE.  */
uint32_t again (uint32_t place);
type_t placetype (uint32_t place);

/* Return the value in PLACE.  It is moved unless its type can be copied.  */
val_t loadfrom (uint32_t place, uint32_t pos);

/* Return the value in PLACE, which has no other use from then on.  */
val_t taken (uint32_t place);

/* Set PLACE, which has no value that must be dropped.  */
void storeto (uint32_t place, val_t v, uint32_t pos);

/* Return a new local with V, and its place.  */
uint32_t keep (val_t v, uint32_t pos);
uint32_t inplace (val_t v, uint32_t pos);

/* Return the value of the local L, which can be copied.  */
val_t copyof (uint32_t l);

/* Move the value in PLACE to a new one that is taken apart, so what is left of
   it is dropped in parts, and return this place.  */
uint32_t apart (uint32_t place, uint32_t pos);

/* Return a reference to PLACE.  BORROW fails if ISMUT is not allowed.  */
val_t refto (uint32_t place, bool ismut, uint32_t pos);
val_t borrow (uint32_t place, bool ismut, uint32_t pos);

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

/* The same if V holds, which `hold` has to keep if it is a place of the
   program: no check looks at what ends a block.  */
void branch (val_t v, uint32_t yes, uint32_t no);
void jump (uint32_t to);

/* Begin and end a scope.  LEAVESCOPES only drops what those from DEPTH on
   have.  */
void enter (void);
void leavescopes (uint32_t depth, uint32_t pos);

/* Drop the locals that end with a scope, from the one at FIRST on.  */
void leaveowned (uint32_t first, uint32_t pos);
void quit (uint32_t pos);

/* Make NAME stand for LOCAL.  */
void bindname (sym_t name, uint32_t mark, uint32_t local);

/* Return which of the functions like D, that a SELF has, is one like WANT.  */
decl_t functionlike (decl_t d, type_t self, list_t want, uint32_t pos);

/* Return the number of the variant that the path or the name N has in the enum
   T, or -1.  */
int variantof (node_t n, type_t t);

/* Store V, unless it never comes, into the local *L, which begins as 0 and is
   at WHERE.  T is the type of all values that meet there.  */
void meet (val_t v, uint32_t *l, type_t *t, uint32_t where, uint32_t pos);

/* Return the value in the local L that MEET has set, or that of no T.  */
val_t met (uint32_t l, type_t t, uint32_t pos);

/* Set V to both ends of the range N, whose type is OF if this is not 0.  */
void bounds (node_t n, type_t of, val_t v[2]);

/* Patterns, in match.c.  */

/* Go to NO unless PLACE is like the pattern N.  */
void test (node_t n, uint32_t place, uint32_t no);

/* Set the names in N.  If ISMOVED, all that has no name is dropped.  */
void bindall (node_t n, uint32_t place, bool ismoved);

/* The same for the value in PLACE, which is moved if a name takes it.  */
void takeapart (node_t n, uint32_t place, uint32_t pos);

/* Return whether N takes a value that cannot be copied out of a T.  */
bool ismoving (node_t n, type_t t);

/* Return whether each value of the type of PLACE is like N.  */
bool iscertain (node_t n, type_t t);

/* Return the value of the match N.  */
val_t match (node_t n, type_t want);

/* The names in <> of a call, in fit.c.  */

/* Return the type of the tree N, or 0 if F does not know enough.  */
type_t typeof_ (node_t n, struct fit *f);

/* Set the arguments in <> that the program wrote.  */
void explicit (struct fit * f, list_t from, uint32_t first, uint32_t pos);

/* Set what the type WANT of the result N tells.  If this owns an object, the
   function makes an owner of a value, which then becomes one.  */
void inferwant (struct fit *f, node_t n, type_t want);

/* Return whether something in the type of the value N of F, whose function has
   the result RESULT, follows later.  Then set TO to a value for a trial.  */
bool islater (struct fit *f, node_t n, node_t result, uint32_t pos, val_t *to);

/* Compute COUNT values for the trees of types TYPES, and write them to TO.
   Numbers without a type wait for the others.  */
void fitall (struct fit *f, const node_t *types_, const node_t *values,
             uint32_t count, val_t *to);

/* Values that are called, in fun.c.  */

/* Return 1 if a call of the closure T changes it, 2 if the first one ends it,
   and else 0.  */
int changes (type_t t);

/* Set V to the values of ARGS, whose types are those in SIGN from FIRST on.  */
void passall (list_t args, list_t sign, uint32_t first, val_t *v);

/* Call what S says with V, where RESULT is the type of the result.  */
val_t indirect (opnd_t what, bool isobject, val_t *v, uint32_t count,
                type_t result, uint32_t pos);

#endif /* MELO_GEN_H */
