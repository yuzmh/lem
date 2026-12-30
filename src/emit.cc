/* emit.cc - Makes machine code with LLVM, and links it with LLD.

   Part of the LEM project, under the MIT License.
   SPDX-License-Identifier: MIT

   MIR already is in SSA, so each statement becomes a few instructions.  Several
   threads run this at once for different units.  They only read what the
   compiler has found, and share nothing else.

   Numbers and pointers are values, and all else is bytes in memory: types.c
   says where each field is, and LLVM never has to know a struct.  */

#include "lld/Common/Driver.h"
#include "llvm/ADT/DenseMap.h"
#include "llvm/ADT/SmallString.h"
#include "llvm/IR/IRBuilder.h"
#include "llvm/IR/LegacyPassManager.h"
#include "llvm/IR/MDBuilder.h"
#include "llvm/IR/Module.h"
#include "llvm/IR/Verifier.h"
#include "llvm/MC/TargetRegistry.h"
#include "llvm/Passes/PassBuilder.h"
#include "llvm/Support/TargetSelect.h"
#include "llvm/Target/TargetMachine.h"
#include "llvm/TargetParser/Host.h"
#include <pthread.h>

/* This comes last, as its macros have short names.  */
#include "lem.h"

using namespace llvm;

LLD_HAS_DRIVER (elf)

namespace
{

/* A module in work, and the function in it.  */
struct emitter
{
    const unit_t *u;
    LLVMContext &c;
    Module &m;
    IRBuilder<> b;

    inst_t inst;
    const mir_t *mir;
    Function *f;
    SmallVector<Value *> locals; /* A value, or the address of its memory.  */
    SmallVector<BasicBlock *> blocks, ends;
    Value *result; /* Where a large result goes.  */

    emitter (const unit_t *u, LLVMContext &c, Module &m)
        : u (u), c (c), m (m), b (c)
    {
    }
};

typedef struct emitter emitter_t;

/* Values of this size or less are passed as an integer.  */
constexpr uint64_t small = 16;

/* Types.  */

/* Return the type of a T that is a value.  */
Type *
typeof_ (emitter_t &e, type_t t)
{
    t = baseof (t);

    if (isfat (t))
        return StructType::get (e.b.getPtrTy (), e.b.getInt64Ty ());

    switch (types.at[t].kind)
    {
    case t_bool:
        return e.b.getInt1Ty ();
    case t_int:
        return e.b.getIntNTy (types.at[t].bits);
    case t_ref:
    case t_ptr:
        return e.b.getPtrTy ();
    }

    switch (t)
    {
    case ty_f16:
        return e.b.getHalfTy ();
    case ty_f32:
        return e.b.getFloatTy ();
    case ty_f64:
        return e.b.getDoubleTy ();
    case ty_f80:
        return Type::getX86_FP80Ty (e.c);
    }

    return Type::getFP128Ty (e.c);
}

/* Return the type that a T is passed as, or null if it has no bytes or is
   passed by its address.  */
Type *
passed (emitter_t &e, type_t t)
{
    uint64_t size = layout (t)->size;

    if (isscalar (t))
        return typeof_ (e, t);

    return size && size <= small ? e.b.getIntNTy (size * 8) : nullptr;
}

/* Return a T that lies at AT.  */
Value *
loadfrom (emitter_t &e, type_t t, Value *at)
{
    Align align (layout (t)->align);

    if (baseof (t) == ty_bool)
        return e.b.CreateTrunc (
            e.b.CreateAlignedLoad (e.b.getInt8Ty (), at, align),
            e.b.getInt1Ty ());

    return e.b.CreateAlignedLoad (typeof_ (e, t), at, align);
}

/* Write the T V to AT.  */
void
storeto (emitter_t &e, type_t t, Value *v, Value *at)
{
    if (baseof (t) == ty_bool)
        v = e.b.CreateZExt (v, e.b.getInt8Ty ());

    e.b.CreateAlignedStore (v, at, Align (layout (t)->align));
}

/* Copy a T from FROM to TO.  */
void
copy (emitter_t &e, type_t t, Value *from, Value *to)
{
    const typeinfo_t *x = layout (t);

    if (from != to)
        e.b.CreateMemCpy (to, Align (x->align), from, Align (x->align),
                          x->size);
}

/* Return new memory for a T.  */
Value *
memory (emitter_t &e, type_t t)
{
    const typeinfo_t *x = layout (t);
    IRBuilder<> first (&e.f->getEntryBlock (), e.f->getEntryBlock ().begin ());
    AllocaInst *at
        = first.CreateAlloca (ArrayType::get (e.b.getInt8Ty (), x->size));

    at->setAlignment (Align (x->align));

    return at;
}

/* Return the address N bytes behind AT.  */
Value *
offset (emitter_t &e, Value *at, uint64_t n)
{
    return n ? e.b.CreateConstInBoundsGEP1_64 (e.b.getInt8Ty (), at, n) : at;
}

/* Functions.  */

/* Return the function I, which is declared if it is new.  */
Function *
declare (emitter_t &e, inst_t i)
{
    const instinfo_t *x = insts.at + i;
    bool isown = x->isextern
                 || (x->decl && attrof (decls.at[x->decl].attrs, "export"));
    std::string name = isown ? x->name : std::string ("lem.") + x->name;

    if (Function *known = e.m.getFunction (name))
        return known;

    SmallVector<Type *> params;
    Type *result = passed (e, x->result);
    bool ismemory = !result && layout (x->result)->size;

    if (ismemory)
        params.push_back (e.b.getPtrTy ());

    each (t, x->params) if (Type *p = passed (e, t)) params.push_back (p);
    else if (layout (t)->size) params.push_back (e.b.getPtrTy ());

    auto *type
        = FunctionType::get (result ? result : e.b.getVoidTy (), params, false);
    auto *f = Function::Create (type, Function::ExternalLinkage, name, e.m);

    f->setDoesNotThrow ();
    f->addFnAttr ("probe-stack", "inline-asm");

    if (!isown)
        f->setVisibility (GlobalValue::HiddenVisibility);

    if (x->result == ty_never)
        f->setDoesNotReturn ();

    if (x->decl && attrof (decls.at[x->decl].attrs, "cold"))
        f->addFnAttr (Attribute::Cold);

    if (x->isinline)
        f->addFnAttr (Attribute::InlineHint);

    /* It changes nothing that others can see.  */
    if (!x->isextern && !x->effects && !ismemory
        && llvm::all_of (params, [] (Type *t) { return !t->isPointerTy (); }))
        f->setOnlyReadsMemory ();

    unsigned at = 0;

    if (ismemory)
    {
        f->addParamAttr (at, Attribute::NoAlias);
        f->addParamAttr (at, Attribute::getWithAlignment (
                                 e.c, Align (layout (x->result)->align)));
        at++;
    }

    each (t, x->params)
    {
        const typeinfo_t *y = types.at + baseof (t);

        if (!layout (t)->size)
            continue;

        if (!passed (e, t))
        {
            f->addParamAttr (at, Attribute::NoAlias);
            f->addParamAttr (at, Attribute::getWithAlignment (
                                     e.c, Align (layout (t)->align)));
        }
        else if (y->kind == t_ref && !isfat (t))
        {
            /* own.c has made sure of all this.  */
            const typeinfo_t *to = layout (y->of);

            f->addParamAttr (at, Attribute::NoAlias);
            f->addParamAttr (at, Attribute::NonNull);
            f->addParamAttr (
                at, Attribute::getWithAlignment (e.c, Align (to->align)));

            if (to->size)
                f->addDereferenceableParamAttr (at, to->size);

            if (!y->ismut)
                f->addParamAttr (at, Attribute::ReadOnly);
        }
        else if (x->isextern && (y->kind == t_int || y->kind == t_bool)
                 && y->bits < 32)
            f->addParamAttr (at,
                             y->issigned ? Attribute::SExt : Attribute::ZExt);

        at++;
    }

    return f;
}

/* Constants.  */

/* Return the address of these bytes.  */
Constant *
bytes (emitter_t &e, StringRef text, uint32_t align)
{
    auto *data = ConstantDataArray::getString (e.c, text, false);
    auto *g = new GlobalVariable (e.m, data->getType (), true,
                                  GlobalValue::PrivateLinkage, data);

    g->setUnnamedAddr (GlobalValue::UnnamedAddr::Global);
    g->setAlignment (Align (align));

    return g;
}

/* Return the address of the static D.  */
Constant *
staticof (emitter_t &e, decl_t d)
{
    std::string name = "lem.static." + utostr (decls.at[d].blob);
    const blob_t *x = blobs.at + decls.at[d].blob;

    if (GlobalVariable *known = e.m.getGlobalVariable (name))
        return known;

    type_t t = baseof (decls.at[d].type);
    Constant *data;

    if (types.at[t].kind == t_ref)
    {
        struct
        {
            const char *at;
            uint64_t n;
        } text;

        memcpy (&text, x->at, sizeof text);
        data = ConstantStruct::getAnon (
            { bytes (e, StringRef (text.at, text.n), 1),
              e.b.getInt64 (text.n) });
    }
    else
        data = ConstantDataArray::getString (
            e.c, StringRef ((const char *)x->at, x->size), false);

    /* Each unit has a copy, and the linker keeps one.  */
    auto *g = new GlobalVariable (e.m, data->getType (), true,
                                  GlobalValue::LinkOnceODRLinkage, data, name);

    g->setVisibility (GlobalValue::HiddenVisibility);
    g->setAlignment (Align (std::max (x->align, 1u)));

    return g;
}

/* Return the constant number I.  Large ones are an address.  */
Value *
constant (emitter_t &e, uint32_t i)
{
    const constant_t *x = e.mir->constants.at + i;
    type_t t = baseof (x->type);

    switch (x->kind)
    {
    case c_text:
        return ConstantStruct::getAnon (
            { bytes (e, StringRef (textof (x->a), lenof (x->a)), 1),
              e.b.getInt64 (lenof (x->a)) });

    case c_blob:
        return bytes (
            e, StringRef ((const char *)blobs.at[x->a].at, blobs.at[x->a].size),
            blobs.at[x->a].align);

    case c_static:
        return staticof (e, x->a);
    }

    Type *type = typeof_ (e, t);

    if (types.at[t].kind == t_bool)
        return e.b.getInt1 (x->bits & 1);

    uint64_t words[] = { (uint64_t)x->bits, (uint64_t)(x->bits >> 64) };
    APInt bits (types.at[t].bits, ArrayRef<uint64_t> (words));

    if (type->isFloatingPointTy ())
        return ConstantFP::get (e.c, APFloat (type->getFltSemantics (), bits));

    return ConstantInt::get (e.c, bits);
}

/* Places and operands.  */

/* Return the address of PLACE without its last LESS steps.  */
Value *
address (emitter_t &e, uint32_t place, uint32_t less = 0)
{
    const mir_t *m = e.mir;
    const place_t *p = m->places.at + place;
    type_t t = m->locals.at[p->local].type;
    Value *at = e.locals[p->local];
    bool isvalue = m->locals.at[p->local].isvalue;

    for (uint32_t i = 0; i + less < p->n; i++)
    {
        proj_t x = m->projs.at[p->first + i];
        const typeinfo_t *y = layout (baseof (t));

        switch (x.kind)
        {
        case p_deref:
            /* A value is the reference itself, and memory has it.  */
            if (!isvalue || i)
                at = loadfrom (e, t, at);

            if (isfat (t))
                at = e.b.CreateExtractValue (at, 0);

            t = y->of;
            break;

        case p_index:
        {
            const local_t *l = m->locals.at + x.a;
            Value *n = l->isvalue ? e.locals[x.a]
                                  : loadfrom (e, l->type, e.locals[x.a]);

            t = y->of;
            at = e.b.CreateInBoundsGEP (
                ArrayType::get (e.b.getInt8Ty (), layout (t)->size), at, n);
            break;
        }

        default:
            at = offset (e, at, itemof (y->places, x.a));
            t = itemof (y->fields, x.a);
        }
    }

    return at;
}

/* Return the value of PLACE, or its address if it is not a scalar.  */
Value *
read (emitter_t &e, uint32_t place)
{
    const place_t *p = e.mir->places.at + place;

    if (!p->n && e.mir->locals.at[p->local].isvalue)
        return e.locals[p->local];

    Value *at = address (e, place);

    return isscalar (p->type) ? loadfrom (e, p->type, at) : at;
}

/* Return O, or its address if it is not a scalar.  */
Value *
operand (emitter_t &e, opnd_t o)
{
    return kindof (o) == v_const ? constant (e, indexof (o))
                                 : read (e, indexof (o));
}

/* Set PLACE to V, which is an address if it is not a scalar.  */
void
write (emitter_t &e, uint32_t place, Value *v)
{
    const place_t *p = e.mir->places.at + place;

    if (!p->n && e.mir->locals.at[p->local].isvalue)
        e.locals[p->local] = v;
    else if (isscalar (p->type))
        storeto (e, p->type, v, address (e, place));
    else if (layout (p->type)->size)
        copy (e, p->type, v, address (e, place));
}

/* Checks.  */

/* End the program unless GOOD.  The code for this is behind the function.  */
void
check (emitter_t &e, Value *good, const stmt_t *s)
{
    BasicBlock *next = BasicBlock::Create (e.c, "", e.f);
    BasicBlock *bad = BasicBlock::Create (e.c, "", e.f);

    e.b.CreateCondBr (good, next, bad,
                      MDBuilder (e.c).createLikelyBranchWeights ());
    e.b.SetInsertPoint (bad);

    std::string text;

    if (s->pos)
    {
        uint32_t line, column;
        const file_t *f = fileat (s->pos, &line, &column);

        text = std::string (f->path) + ":" + utostr (line) + ":"
               + utostr (column) + ": ";
    }

    text += std::string (reasons[s->why]) + "\n";

    auto stop = e.m.getOrInsertFunction (
        "lem.panic",
        FunctionType::get (e.b.getVoidTy (),
                           { e.b.getPtrTy (), e.b.getInt64Ty () }, false));

    if (auto *f = dyn_cast<Function> (stop.getCallee ()); f && f->empty ())
    {
        f->setVisibility (GlobalValue::HiddenVisibility);
        f->setDoesNotReturn ();
        f->setDoesNotThrow ();
        f->addFnAttr (Attribute::Cold);
        f->addFnAttr (Attribute::NoInline);
    }

    e.b.CreateCall (stop, { bytes (e, text, 1), e.b.getInt64 (text.size ()) });
    e.b.CreateUnreachable ();
    e.b.SetInsertPoint (next);
}

/* Return A op B for two integers of the type T.  */
Value *
integers (emitter_t &e, const stmt_t *s, type_t t, Value *a, Value *b)
{
    bool issigned = types.at[t].issigned, isopen = s->check == x_checked;
    bool nuw = !issigned && !isopen, nsw = issigned && !isopen;
    Intrinsic::ID checked;

    switch (s->op)
    {
    case o_add:
        checked = issigned ? Intrinsic::sadd_with_overflow
                           : Intrinsic::uadd_with_overflow;
        break;
    case o_sub:
        checked = issigned ? Intrinsic::ssub_with_overflow
                           : Intrinsic::usub_with_overflow;
        break;
    case o_mul:
        checked = issigned ? Intrinsic::smul_with_overflow
                           : Intrinsic::umul_with_overflow;
        break;
    case o_div:
    case o_rem:
        if (isopen)
        {
            /* The smallest number divided by -1.  */
            unsigned bits = types.at[t].bits;
            Value *least
                = ConstantInt::get (e.c, APInt::getSignedMinValue (bits));
            Value *one = ConstantInt::getAllOnesValue (a->getType ());

            check (e,
                   e.b.CreateOr (e.b.CreateICmpNE (a, least),
                                 e.b.CreateICmpNE (b, one)),
                   s);
        }

        return s->op == o_div
                   ? issigned ? e.b.CreateSDiv (a, b) : e.b.CreateUDiv (a, b)
               : issigned ? e.b.CreateSRem (a, b)
                          : e.b.CreateURem (a, b);
    case o_and:
        return e.b.CreateAnd (a, b);
    case o_or:
        return e.b.CreateOr (a, b);
    case o_xor:
        return e.b.CreateXor (a, b);
    case o_shl:
        return e.b.CreateShl (a, b);
    case o_shr:
        return issigned ? e.b.CreateAShr (a, b) : e.b.CreateLShr (a, b);
    case o_addw:
        return e.b.CreateAdd (a, b);
    case o_subw:
        return e.b.CreateSub (a, b);
    case o_mulw:
        return e.b.CreateMul (a, b);
    case o_eq:
        return e.b.CreateICmpEQ (a, b);
    case o_ne:
        return e.b.CreateICmpNE (a, b);
    case o_lt:
        return issigned ? e.b.CreateICmpSLT (a, b) : e.b.CreateICmpULT (a, b);
    case o_le:
        return issigned ? e.b.CreateICmpSLE (a, b) : e.b.CreateICmpULE (a, b);
    case o_gt:
        return issigned ? e.b.CreateICmpSGT (a, b) : e.b.CreateICmpUGT (a, b);
    default:
        return issigned ? e.b.CreateICmpSGE (a, b) : e.b.CreateICmpUGE (a, b);
    }

    if (!isopen)
        return s->op == o_add   ? e.b.CreateAdd (a, b, "", nuw, nsw)
               : s->op == o_sub ? e.b.CreateSub (a, b, "", nuw, nsw)
                                : e.b.CreateMul (a, b, "", nuw, nsw);

    Value *both = e.b.CreateBinaryIntrinsic (checked, a, b);

    check (e, e.b.CreateNot (e.b.CreateExtractValue (both, 1)), s);

    return e.b.CreateExtractValue (both, 0);
}

/* Return A op B for two floats.  */
Value *
floats (emitter_t &e, uint8_t op, Value *a, Value *b)
{
    switch (op)
    {
    case o_add:
        return e.b.CreateFAdd (a, b);
    case o_sub:
        return e.b.CreateFSub (a, b);
    case o_mul:
        return e.b.CreateFMul (a, b);
    case o_div:
        return e.b.CreateFDiv (a, b);
    case o_rem:
        return e.b.CreateFRem (a, b);
    case o_eq:
        return e.b.CreateFCmpOEQ (a, b);
    case o_ne:
        return e.b.CreateFCmpUNE (a, b);
    case o_lt:
        return e.b.CreateFCmpOLT (a, b);
    case o_le:
        return e.b.CreateFCmpOLE (a, b);
    case o_gt:
        return e.b.CreateFCmpOGT (a, b);
    }

    return e.b.CreateFCmpOGE (a, b);
}

/* Return the value of the cast S.  */
Value *
convert (emitter_t &e, const stmt_t *s)
{
    type_t from = baseof (opndtype (e.mir, s->a));
    type_t t = baseof (e.mir->places.at[s->dst].type);
    const typeinfo_t *a = types.at + from, *b = types.at + t;
    Value *v = operand (e, s->a);
    Type *to = typeof_ (e, t);

    if (b->kind == t_float)
        return a->kind == t_float ? e.b.CreateFPCast (v, to)
               : a->issigned      ? e.b.CreateSIToFP (v, to)
                                  : e.b.CreateUIToFP (v, to);

    if (a->kind == t_float)
        return e.b.CreateIntrinsic (b->issigned ? Intrinsic::fptosi_sat
                                                : Intrinsic::fptoui_sat,
                                    { to, v->getType () }, { v });

    if (a->kind == t_int || a->kind == t_bool)
        return b->kind == t_ptr ? e.b.CreateIntToPtr (v, to)
                                : e.b.CreateIntCast (v, to, a->issigned);

    if (b->kind == t_int)
        return e.b.CreatePtrToInt (v, to);

    if (isfat (t))
    {
        /* An array becomes a slice.  */
        Value *both = PoisonValue::get (to);

        both = e.b.CreateInsertValue (both, v, 0);

        return e.b.CreateInsertValue (both,
                                      e.b.getInt64 (types.at[a->of].value), 1);
    }

    return isfat (from) ? e.b.CreateExtractValue (v, 0) : v;
}

/* Call function I with the operands in LIST, and return its result.  A large
   one goes to the address TO.  */
Value *
call (emitter_t &e, const stmt_t *s)
{
    const mir_t *m = e.mir;
    const instinfo_t *x = insts.at + s->fn;
    Function *f = declare (e, s->fn);
    SmallVector<Value *> args;
    Value *to = nullptr;
    Type *result = passed (e, x->result);

    if (!result && layout (x->result)->size)
        args.push_back (to = address (e, s->dst));

    each (t, x->params)
    {
        opnd_t o = m->lists.at[s->list + 1 + i_t];

        if (!layout (t)->size)
            continue;

        Value *v = operand (e, o);

        if (Type *p = passed (e, t))
        {
            if (!isscalar (t))
                v = e.b.CreateAlignedLoad (p, v, Align (layout (t)->align));
        }
        else if (kindof (o) != v_move || m->places.at[indexof (o)].n)
        {
            /* The function owns what it gets.  */
            Value *own = memory (e, t);

            copy (e, t, v, own);
            v = own;
        }

        args.push_back (v);
    }

    CallInst *c = e.b.CreateCall (f, args);

    c->setAttributes (f->getAttributes ());

    if (!s->dst || to || !result)
        return nullptr;

    if (isscalar (x->result))
        return c;

    e.b.CreateAlignedStore (c, address (e, s->dst),
                            Align (layout (x->result)->align));

    return nullptr;
}

/* Write the parts of S.  */
void
make (emitter_t &e, const stmt_t *s)
{
    const uint32_t *list = e.mir->lists.at + s->list;
    type_t t = baseof (e.mir->places.at[s->dst].type);
    const typeinfo_t *x = layout (t);

    if (x->kind == t_ref)
    {
        Value *both = PoisonValue::get (typeof_ (e, t));

        both = e.b.CreateInsertValue (both, operand (e, list[1]), 0);
        both = e.b.CreateInsertValue (both, operand (e, list[2]), 1);
        write (e, s->dst, both);

        return;
    }

    Value *at = address (e, s->dst);

    if (x->kind == t_enum)
    {
        type_t tag = tagof (t);

        storeto (
            e, tag,
            ConstantInt::get (typeof_ (e, tag), itemof (x->numbers, s->op)),
            at);
        at = offset (e, at, itemof (x->places, s->op));
        x = layout (itemof (x->fields, s->op));
    }

    for (uint32_t i = 0; i < list[0]; i++)
    {
        type_t of = x->kind == t_array ? x->of : itemof (x->fields, i);
        const typeinfo_t *y = layout (of);

        if (!y->size || !list[i + 1])
            continue;

        Value *to = offset (
            e, at, x->kind == t_array ? i * y->size : itemof (x->places, i));
        Value *v = operand (e, list[i + 1]);

        if (isscalar (of))
            storeto (e, of, v, to);
        else
            copy (e, of, v, to);
    }
}

/* Set all elements of the array of S.  */
void
fill (emitter_t &e, const stmt_t *s)
{
    type_t t = baseof (e.mir->places.at[s->dst].type);
    const typeinfo_t *x = layout (t), *y = layout (x->of);
    Value *at = address (e, s->dst), *v = operand (e, s->a);
    auto *known = dyn_cast<Constant> (v);

    if (!x->size)
        return;

    if (isscalar (x->of) && ((known && known->isNullValue ()) || y->size == 1))
    {
        Value *byte = known && known->isNullValue ()
                          ? e.b.getInt8 (0)
                          : e.b.CreateIntCast (v, e.b.getInt8Ty (), false);

        e.b.CreateMemSet (at, byte, x->size, Align (x->align));
        return;
    }

    BasicBlock *from = e.b.GetInsertBlock ();
    BasicBlock *body = BasicBlock::Create (e.c, "", e.f);
    BasicBlock *end = BasicBlock::Create (e.c, "", e.f);

    e.b.CreateBr (body);
    e.b.SetInsertPoint (body);

    PHINode *i = e.b.CreatePHI (e.b.getInt64Ty (), 2);
    Value *to = e.b.CreateInBoundsGEP (
        ArrayType::get (e.b.getInt8Ty (), y->size), at, i);

    if (isscalar (x->of))
        storeto (e, x->of, v, to);
    else
        copy (e, x->of, v, to);

    Value *next = e.b.CreateNUWAdd (i, e.b.getInt64 (1));

    i->addIncoming (e.b.getInt64 (0), from);
    i->addIncoming (next, body);
    e.b.CreateCondBr (e.b.CreateICmpEQ (next, e.b.getInt64 (x->value)), end,
                      body);
    e.b.SetInsertPoint (end);
}

/* Drop what is in the place of S.  */
void
drop (emitter_t &e, const stmt_t *s)
{
    BasicBlock *end = nullptr;

    if (s->a)
    {
        BasicBlock *yes = BasicBlock::Create (e.c, "", e.f);

        end = BasicBlock::Create (e.c, "", e.f);
        e.b.CreateCondBr (operand (e, s->a), yes, end);
        e.b.SetInsertPoint (yes);
    }

    e.b.CreateCall (declare (e, s->fn), { address (e, s->place) });

    if (end)
    {
        e.b.CreateBr (end);
        e.b.SetInsertPoint (end);
    }
}

/* Statements.  */

void
statement (emitter_t &e, const stmt_t *s)
{
    const mir_t *m = e.mir;
    type_t t = s->dst ? baseof (m->places.at[s->dst].type) : 0;

    switch (s->kind)
    {
    case s_use:
        /* Without a value, nothing reads the result.  */
        if (s->a)
            write (e, s->dst, operand (e, s->a));
        else if (!m->places.at[s->dst].n && isscalar (t))
            write (e, s->dst, PoisonValue::get (typeof_ (e, t)));
        break;

    case s_bin:
    {
        type_t of = baseof (opndtype (m, s->a));
        Value *a = operand (e, s->a), *b = operand (e, s->b);

        write (e, s->dst,
               types.at[of].kind == t_float ? floats (e, s->op, a, b)
                                            : integers (e, s, of, a, b));
        break;
    }

    case s_un:
    {
        Value *a = operand (e, s->a);

        if (s->op == o_not)
            write (e, s->dst, e.b.CreateNot (a));
        else if (types.at[t].kind == t_float)
            write (e, s->dst, e.b.CreateFNeg (a));
        else
        {
            stmt_t x = *s;

            x.op = o_sub;
            write (
                e, s->dst,
                integers (e, &x, t, Constant::getNullValue (a->getType ()), a));
        }
        break;
    }

    case s_cast:
        write (e, s->dst, convert (e, s));
        break;

    case s_ref:
    case s_addr:
    {
        uint8_t kind = types.at[m->places.at[s->place].type].kind;
        const place_t *p = m->places.at + s->place;

        if (kind != t_slice && kind != t_str)
            write (e, s->dst, address (e, s->place));
        else if (p->n == 1 && m->locals.at[p->local].isvalue)
            write (e, s->dst, e.locals[p->local]);
        else
            write (e, s->dst, loadfrom (e, t, address (e, s->place, 1)));
        break;
    }

    case s_len:
        write (e, s->dst, e.b.CreateExtractValue (operand (e, s->a), 1));
        break;

    case s_make:
        make (e, s);
        break;

    case s_fill:
        fill (e, s);
        break;

    case s_tag:
        write (e, s->dst, loadfrom (e, t, address (e, s->place)));
        break;

    case s_call:
        if (Value *v = call (e, s))
            write (e, s->dst, v);
        break;

    case s_offset:
    {
        Value *a = operand (e, s->a), *n = operand (e, s->b);
        type_t of = types.at[t].of;

        if (!s->list)
        {
            /* This may leave the object, so LLVM must not think otherwise.  */
            write (e, s->dst,
                   e.b.CreateGEP (
                       ArrayType::get (e.b.getInt8Ty (), layout (of)->size), a,
                       n));
            break;
        }

        if (types.at[of].kind == t_slice)
            of = types.at[of].of;

        Value *high = operand (e, m->lists.at[s->list + 1]);
        Value *at = e.b.CreateInBoundsGEP (
            ArrayType::get (e.b.getInt8Ty (), layout (of)->size),
            e.b.CreateExtractValue (a, 0), n);

        a = e.b.CreateInsertValue (a, at, 0);
        write (e, s->dst,
               e.b.CreateInsertValue (a, e.b.CreateNUWSub (high, n), 1));
        break;
    }

    case s_check:
        check (e, operand (e, s->a), s);
        break;

    case s_bound:
        check (e, e.b.CreateICmpULT (operand (e, s->a), operand (e, s->b)), s);
        break;

    case s_drop:
        drop (e, s);
        break;
    }
}

/* Give the parameters and the other locals their places.  */
void
setlocals (emitter_t &e)
{
    const mir_t *m = e.mir;
    const instinfo_t *x = insts.at + e.inst;
    auto *arg = e.f->arg_begin ();

    e.locals.assign (m->locals.n, nullptr);
    e.result = nullptr;

    if (!passed (e, x->result) && layout (x->result)->size)
        e.result = &*arg++;

    /* A large result is written where the caller wants it.  */
    e.locals[0] = e.result ? e.result : memory (e, x->result);

    each (t, x->params)
    {
        uint32_t l = i_t + 1;

        if (!layout (t)->size)
        {
            e.locals[l] = memory (e, t);
            continue;
        }

        Value *v = &*arg++;

        if (m->locals.at[l].isvalue || !passed (e, t))
        {
            e.locals[l] = v;
            continue;
        }

        e.locals[l] = memory (e, t);

        if (isscalar (t))
            storeto (e, t, v, e.locals[l]);
        else
            e.b.CreateAlignedStore (v, e.locals[l], Align (layout (t)->align));
    }
}

/* Reserve memory for the locals that a place names.  Those that `ssa` replaced
   are not named any more.  */
void
needlocal (emitter_t &e, uint32_t place)
{
    const place_t *p = e.mir->places.at + place;

    if (!e.locals[p->local] && !e.mir->locals.at[p->local].isvalue)
        e.locals[p->local] = memory (e, e.mir->locals.at[p->local].type);
}

void
needopnd (mir_t *m, opnd_t *o, void *data)
{
    (void)m;

    if (kindof (*o) == v_copy || kindof (*o) == v_move)
        needlocal (*static_cast<emitter_t *> (data), indexof (*o));
}

/* Make the function I.  */
void
define (emitter_t &e, inst_t i, bool isown)
{
    const mir_t *m = insts.at[i].mir;

    e.inst = i;
    e.mir = m;
    e.f = declare (e, i);

    if (!isown)
        e.f->setLinkage (GlobalValue::AvailableExternallyLinkage);

    BasicBlock *entry = BasicBlock::Create (e.c, "", e.f);

    e.blocks.assign (m->blocks.n, nullptr);
    e.ends.assign (m->blocks.n, nullptr);

    for (uint32_t k = 0; k < m->order.n; k++)
        e.blocks[m->order.at[k]] = BasicBlock::Create (e.c, "", e.f);

    e.b.SetInsertPoint (entry);
    setlocals (e);

    for (uint32_t k = 0; k < m->order.n; k++)
    {
        const block_t *x = m->blocks.at + m->order.at[k];

        for (uint32_t j = 0; j < x->stmts.n; j++)
        {
            stmt_t *s = x->stmts.at + j;

            if (s->dst)
                needlocal (e, s->dst);

            if (s->place)
                needlocal (e, s->place);

            eachopnd (const_cast<mir_t *> (m), s, needopnd, &e);
        }
    }

    e.b.CreateBr (e.blocks[1]);

    for (uint32_t k = 0; k < m->order.n; k++)
    {
        uint32_t number = m->order.at[k];
        const block_t *x = m->blocks.at + number;

        e.b.SetInsertPoint (e.blocks[number]);

        for (uint32_t j = 0; j < x->stmts.n; j++)
        {
            const stmt_t *s = x->stmts.at + j;

            if (s->kind == s_phi)
                write (e, s->dst,
                       e.b.CreatePHI (typeof_ (e, m->places.at[s->dst].type),
                                      x->from.n));
            else
                statement (e, s);
        }

        e.ends[number] = e.b.GetInsertBlock ();

        switch (x->end)
        {
        case e_goto:
            e.b.CreateBr (e.blocks[x->to[0]]);
            break;

        case e_if:
            if (x->to[0] == x->to[1])
                e.b.CreateBr (e.blocks[x->to[0]]);
            else
                e.b.CreateCondBr (operand (e, x->cond), e.blocks[x->to[0]],
                                  e.blocks[x->to[1]]);
            break;

        case e_return:
        {
            type_t t = insts.at[i].result;
            Type *p = passed (e, t);

            if (!p)
                e.b.CreateRetVoid ();
            else if (isscalar (t))
                e.b.CreateRet (loadfrom (e, t, e.locals[0]));
            else
                e.b.CreateRet (e.b.CreateAlignedLoad (
                    p, e.locals[0], Align (layout (t)->align)));
            break;
        }

        default:
            e.b.CreateUnreachable ();
        }
    }

    /* Now all values that come around loops are known.  */
    for (uint32_t k = 0; k < m->order.n; k++)
    {
        const block_t *x = m->blocks.at + m->order.at[k];

        for (uint32_t j = 0; j < x->stmts.n && x->stmts.at[j].kind == s_phi;
             j++)
        {
            const stmt_t *s = x->stmts.at + j;
            const uint32_t *list = m->lists.at + s->list;
            auto *phi = cast<PHINode> (e.locals[m->places.at[s->dst].local]);

            for (uint32_t n = 1; n < list[0]; n += 2)
                phi->addIncoming (list[n + 1]
                                      ? operand (e, list[n + 1])
                                      : PoisonValue::get (phi->getType ()),
                                  e.ends[list[n]]);
        }
    }
}

/* Make `main`, and what prints the text of a failed check.  */
void
begin (emitter_t &e)
{
    Type *i32 = e.b.getInt32Ty (), *i64 = e.b.getInt64Ty ();
    Type *ptr = e.b.getPtrTy (), *none = e.b.getVoidTy ();
    Function *stop = e.m.getFunction ("lem.panic");

    if (!stop)
        stop = Function::Create (FunctionType::get (none, { ptr, i64 }, false),
                                 Function::ExternalLinkage, "lem.panic", e.m);

    stop->setVisibility (GlobalValue::HiddenVisibility);
    e.b.SetInsertPoint (BasicBlock::Create (e.c, "", stop));
    e.b.CreateCall (
        e.m.getOrInsertFunction (
            "write", FunctionType::get (i64, { i32, ptr, i64 }, false)),
        { e.b.getInt32 (2), stop->getArg (0), stop->getArg (1) });
    e.b.CreateCall (
        e.m.getOrInsertFunction ("abort", FunctionType::get (none, false)));
    e.b.CreateUnreachable ();

    auto *f = Function::Create (FunctionType::get (i32, { i32, ptr }, false),
                                Function::ExternalLinkage, "main", e.m);
    BasicBlock *entry = BasicBlock::Create (e.c, "", f);

    e.b.SetInsertPoint (entry);

    if (!e.u->istest)
    {
        Value *v = e.b.CreateCall (declare (e, e.u->tests[0]));

        e.b.CreateRet (v->getType () == i32 ? v : e.b.getInt32 (0));

        return;
    }

    /* The first argument is the number of the test.  */
    Value *at = e.b.CreateConstInBoundsGEP1_64 (ptr, f->getArg (1), 1);
    Value *n
        = e.b.CreateCall (e.m.getOrInsertFunction (
                              "atoi", FunctionType::get (i32, { ptr }, false)),
                          { e.b.CreateLoad (ptr, at) });
    BasicBlock *other = BasicBlock::Create (e.c, "", f);
    SwitchInst *which = e.b.CreateSwitch (n, other, e.u->ntests);

    e.b.SetInsertPoint (other);
    e.b.CreateRet (e.b.getInt32 (2));

    for (uint32_t i = 0; i < e.u->ntests; i++)
    {
        BasicBlock *one = BasicBlock::Create (e.c, "", f);

        which->addCase (e.b.getInt32 (i), one);
        e.b.SetInsertPoint (one);
        e.b.CreateCall (declare (e, e.u->tests[i]));
        e.b.CreateRet (e.b.getInt32 (0));
    }
}

void
start ()
{
    InitializeNativeTarget ();
    InitializeNativeTargetAsmPrinter ();
}

/* Return a new target machine for programs, or end.  */
std::unique_ptr<TargetMachine>
newmachine (bool isrelease)
{
    static pthread_once_t once = PTHREAD_ONCE_INIT;

    pthread_once (&once, start);

    Triple triple (sys::getDefaultTargetTriple ());
    std::string error;
    const Target *target = TargetRegistry::lookupTarget (triple, error);

    if (!target)
        die ("%s", error.c_str ());

    return std::unique_ptr<TargetMachine> (target->createTargetMachine (
        triple, "", "", TargetOptions (), Reloc::PIC_, std::nullopt,
        isrelease ? CodeGenOptLevel::Default : CodeGenOptLevel::None));
}

/* Run the passes of LLVM.  A build for development runs none.  */
void
optimize (Module &m, TargetMachine &tm)
{
    PassBuilder builder (&tm);
    LoopAnalysisManager loops;
    FunctionAnalysisManager functions;
    CGSCCAnalysisManager calls;
    ModuleAnalysisManager modules;

    builder.registerModuleAnalyses (modules);
    builder.registerCGSCCAnalyses (calls);
    builder.registerFunctionAnalyses (functions);
    builder.registerLoopAnalyses (loops);
    builder.crossRegisterProxies (loops, functions, calls, modules);
    builder.buildPerModuleDefaultPipeline (OptimizationLevel::O2)
        .run (m, modules);
}

}

extern "C" void
lem_emit (const unit_t *u, char **out, size_t *size)
{
    LLVMContext c;
    Module m ("lem", c);
    auto tm = newmachine (u->isrelease);

    c.setDiscardValueNames (!u->isprinted);
    m.setTargetTriple (tm->getTargetTriple ());
    m.setDataLayout (tm->createDataLayout ());
    m.setPICLevel (PICLevel::BigPIC);
    m.setPIELevel (PIELevel::Large);

    emitter_t e (u, c, m);

    for (uint32_t i = 0; i < u->nown; i++)
        define (e, u->own[i], true);

    for (uint32_t i = 0; i < u->nseen; i++)
        define (e, u->seen[i], false);

    if (u->hasmain)
        begin (e);

#ifndef NDEBUG
    if (verifyModule (m, &errs ()))
        die ("the compiler made wrong code for LLVM");
#endif

    if (u->isrelease)
        optimize (m, *tm);

    if (u->isprinted)
        m.print (outs (), nullptr);

    SmallString<0> buffer;
    raw_svector_ostream stream (buffer);
    legacy::PassManager passes;

    if (tm->addPassesToEmitFile (passes, stream, nullptr,
                                 CodeGenFileType::ObjectFile, true))
        die ("LLVM cannot make object files for this processor");

    passes.run (m);
    *size = buffer.size ();
    *out = static_cast<char *> (malloc (buffer.size () + 1));

    if (!*out)
        die ("there is no memory");

    memcpy (*out, buffer.data (), buffer.size ());
}

extern "C" bool
lem_link (const char *const *args, size_t n)
{
    lld::Result r = lld::lldMain (ArrayRef<const char *> (args, n), outs (),
                                  errs (), { { lld::Gnu, &lld::elf::link } });

    return !r.retCode;
}
