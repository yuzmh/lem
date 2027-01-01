/* emit.h - What the files of this folder share.

   Part of the Melo project, under the MIT License.
   SPDX-License-Identifier: MIT

   MIR already is in SSA, so each statement becomes a few instructions.  Several
   threads run this at once for different units.  They only read what the
   compiler has found, and share nothing else.

   Numbers and pointers are values, and all else is bytes in memory: the layout
   says where each field is, and LLVM never has to know a struct.  */

#ifndef MELO_EMIT_H
#define MELO_EMIT_H

#include "llvm/ADT/SmallString.h"
#include "llvm/ADT/StringExtras.h"
#include "llvm/IR/ConstantRange.h"
#include "llvm/IR/IRBuilder.h"
#include "llvm/IR/IntrinsicInst.h"
#include "llvm/IR/MDBuilder.h"
#include "llvm/IR/Module.h"
#include "llvm/Target/TargetMachine.h"

/* This comes last, as its macros have short names.  */
#ifdef MELO_SELF
#include "view.h"
#else
#include "melo.h"
#endif

using namespace llvm;

typedef struct debug debug_t;

/* The functions that the compiler makes, as `mangled` names them.  */
#define PANIC "_M_x5panic"
#define INDEX "_M_x5index"
#define HALT "_M_x4halt"
#define STOPS "_M_x5stops"

/* A module in work, and the function in it.  */
struct emitter
{
    const unit_t *u;
    LLVMContext &c;
    Module &m;
    IRBuilder<> b;
    IntegerType *word; /* A `usize`.  */

    inst_t inst;
    const char *places = nullptr; /* The symbol of its texts, or NULL.  */
    const mir_t *mir;
    Function *f;
    SmallVector<Value *> locals; /* A value, or the address of its memory.  */
    SmallVector<BasicBlock *> blocks, ends;
    Value *result;                 /* Where a large result goes.  */
    Value *over = nullptr;         /* The last result that may not fit.  */
    uint32_t check = 0;            /* The number of the check in work.  */
    SmallPtrSet<Value *, 4> loose; /* Addresses in packed structs.  */

    struct
    {
        Value *at = nullptr, *i = nullptr, *is = nullptr;
        uint64_t size = 0;
    } elements[4]; /* The last ones that places led to, */

    unsigned nelements = 0; /* and how many there were.  */
    debug_t *d = nullptr;   /* With -g, what debug.cc knows.  */

    emitter (const unit_t *u, LLVMContext &c, Module &m)
        : u (u), c (c), m (m), b (c), word (b.getIntNTy (target.word * 8))
    {
    }
};

typedef struct emitter emitter_t;

/* Return the type of a T that is a value.  */
Type *typeof_ (emitter_t &e, type_t t);

/* Return the type of what is behind the address in the fat T: a length, or the
   address of a table.  */
Type *second (emitter_t &e, type_t t);

/* A part of a value that has a register of its own: a TYPE at AT.  If each such
   value has an OF there, that is its type, or else 0.  */
struct part
{
    uint64_t at;
    Type *type;
    type_t of;
};

typedef struct part part_t;
typedef SmallVector<part_t, 4> parts_t;

/* Return the parts that a T is passed as, or with ISRESULT returned as.  There
   are none if it has no bytes, or if its address is passed.  */
parts_t partsof_ (emitter_t &e, type_t t, bool isresult = false);

/* Return the type that a T is returned as, or null as above.  */
Type *resultof (emitter_t &e, type_t t);

/* Return what the address AT of a T is a multiple of.  */
Align alignof_ (emitter_t &e, type_t t, Value *at);

/* Return a T that lies at AT.  With ISEXACT, it is read exactly once.  */
Value *loadfrom (emitter_t &e, type_t t, Value *at, bool isexact = false);

/* Return a fat reference, and part I of one: its address, or its length.  */
Value *both (emitter_t &e, Value *at, Value *n);
Value *half (emitter_t &e, Value *v, unsigned i);

/* Tell LLVM that what V loads is always set, or between two numbers.  */
void alwaysset (LoadInst *v);
void within (LoadInst *v, const ConstantRange &range);

/* Return what each T is known to be in, and each length behind a T.  */
std::optional<ConstantRange> rangeof (type_t t);
ConstantRange lengths (type_t t);

/* Write the T V to AT.  */
void storeto (emitter_t &e, type_t t, Value *v, Value *at,
              bool isexact = false);

/* Return the part P of the T at AT, or write V to it.  */
Value *loadpart (emitter_t &e, type_t t, const part_t &p, Value *at);
void storepart (emitter_t &e, type_t t, const part_t &p, Value *v, Value *at);

/* Return the T at AT as a function returns it, or write such a value to AT.  */
Value *gather (emitter_t &e, type_t t, Value *at);
void scatter (emitter_t &e, type_t t, Value *v, Value *at);

/* Return whether V is zero, or the address of a constant that is.  */
bool iszero (Value *v);

/* Copy a T from FROM to TO.  */
void copy (emitter_t &e, type_t t, Value *from, Value *to);

/* Return new memory for a T.  */
Value *memory (emitter_t &e, type_t t);

/* Return N as a `usize`.  */
ConstantInt *wordof (emitter_t &e, uint64_t n);

/* Return the address N bytes behind AT, and that of element I behind AT if each
   has SIZE bytes.  */
Value *offset (emitter_t &e, Value *at, uint64_t n);
Value *element (emitter_t &e, uint64_t size, Value *at, Value *i);

/* Return the same, which may be an address that this block has already.  */
Value *sameelement (emitter_t &e, uint64_t size, Value *at, Value *i);

/* Call the function NAME of a library or of the compiler with ARGS, and return
   its result of the type OF.  */
CallInst *callto (emitter_t &e, const char *name, Type *of,
                  ArrayRef<Value *> args);

/* Return the type of a function with the first N types in LIST as parameters
   and the result OF.  With ISOBJECT, the first is an object of known type.  */
FunctionType *shapeof (emitter_t &e, list_t list, uint32_t n, type_t of,
                       bool isobject, bool isopen = false);

/* Return what is known of its parameters and its result.  With ISC, it is
   called as in C, where small numbers are made wider.  */
AttributeList factsof (emitter_t &e, list_t list, uint32_t n, type_t of,
                       bool isobject, bool isc, bool isextern);

/* Return the function I, which is declared if it is new.  */
Function *declare (emitter_t &e, inst_t i);

/* Return the address of these bytes.  */
Constant *bytes (emitter_t &e, StringRef text, uint32_t align);

/* Return the address of PLACE without its last LESS steps.  */
Value *address (emitter_t &e, uint32_t place, uint32_t less = 0);

/* Return O, or its address if it is not a scalar.  */
Value *operand (emitter_t &e, opnd_t o);

/* Set PLACE to V, which is an address if it is not a scalar.  */
void write (emitter_t &e, uint32_t place, Value *v);

/* End the program unless GOOD.  The code for this is behind the function.  */
void check (emitter_t &e, Value *is, const stmt_t *s, bool isgood = true);

/* Return A op B for two integers of the type T.  */
Value *integers (emitter_t &e, const stmt_t *s, type_t t, Value *a, Value *b);

/* Return A op B for two floats.  */
Value *floats (emitter_t &e, uint8_t op, Value *a, Value *b);

/* Show LLVM each a * b + c in F.  */
void pairproducts (emitter_t &e, Function *f);

/* Return the value of the cast S.  */
Value *convert (emitter_t &e, const stmt_t *s);

/* Return what the function of the compiler S makes of numbers, or do what it
   does.  */
Value *mathof (emitter_t &e, const stmt_t *s);

/* Return what the function Q of LLVM makes of numbers or vectors, or null if it
   has none.  */
Value *directof (emitter_t &e, uint8_t q, Value *a, Value *b, bool issigned);

/* Compute with arrays of numbers, as S says.  */
void lanes (emitter_t &e, const stmt_t *s);
void does (emitter_t &e, const stmt_t *s);

/* Compute what the processor of a function in M has no instruction for.  */
void expandrounds (Module &m, TargetMachine &tm);

/* Do what S does to an atomic, or its instructions.  */
void atomic (emitter_t &e, const stmt_t *s);
void assembly (emitter_t &e, const stmt_t *s);

void statement (emitter_t &e, const stmt_t *s);

/* What debug.cc writes, if there is a -g: for the unit, for the function in
   work, for its code that comes from POS, for local L in memory, for its new
   value V, for the values at the start of a block, and for the static I.  */
void debugstart (emitter_t &e);
void debugend (emitter_t &e);
void debugfunction (emitter_t &e);
void debugat (emitter_t &e, uint32_t pos);
void debuglocal (emitter_t &e, uint32_t l);
void debugvalue (emitter_t &e, uint32_t l, Value *v);
void debugstatic (emitter_t &e, decl_t i, GlobalVariable *g);

/* Make the part of LLVM for the target known, and no other.  If this LLVM does
   not have it, there is no such target then.  */
void startpart ();

/* Return a new target machine for programs, or end.  */
std::unique_ptr<TargetMachine> newmachine ();

/* Set what M is for.  */
void aim (Module &m, TargetMachine &tm);

/* Give each function in M what the passes have to know of the processor.  */
void setattributes (Module &m);

/* Make the function I.  */
void define (emitter_t &e, inst_t i, bool isown);

#endif /* MELO_EMIT_H */
