/* op.cc - Checks, operators and casts.

   Part of the LEM project, under the MIT License.
   SPDX-License-Identifier: MIT.  */

#include "emit/emit.h"

/* Checks.  */

/* End the program if IS is not ISGOOD.  The code for this is behind the
   function.  */
void
check (emitter_t &e, Value *is, const stmt_t *s, bool isgood)
{
    BasicBlock *next = BasicBlock::Create (e.c, "", e.f);
    BasicBlock *bad = BasicBlock::Create (e.c, "", e.f);

    MDBuilder md (e.c);

    if (isgood)
        e.b.CreateCondBr (is, next, bad, md.createLikelyBranchWeights ());
    else
        e.b.CreateCondBr (is, bad, next, md.createUnlikelyBranchWeights ());

    e.b.SetInsertPoint (bad);

    /* The texts are in an object file of their own; see build/text.c.  */
    if (!e.places)
        e.places = mangled ('p', insts.at[e.inst].name);

    auto *texts = e.m.getGlobalVariable (e.places);

    if (!texts)
    {
        texts = new GlobalVariable (e.m, e.b.getInt32Ty (), true,
                                    GlobalValue::ExternalLinkage, nullptr,
                                    e.places);
        texts->setVisibility (GlobalValue::HiddenVisibility);
    }

    auto stop = e.m.getOrInsertFunction (
        PANIC,
        FunctionType::get (e.b.getVoidTy (), { e.b.getPtrTy () }, false));
    bool isown = roleof (r_panic) && options.run == run_main;

    if (auto *f = dyn_cast<Function> (stop.getCallee ()); f && f->empty ())
    {
        f->setVisibility (GlobalValue::HiddenVisibility);
        f->setDoesNotReturn ();
        f->setDoesNotThrow ();
        f->addFnAttr (Attribute::Cold);
        f->addFnAttr (Attribute::NoInline);

        /* Nobody sees what the program wrote before, unless it has a function
           of its own for this.  */
        if (!isown)
            f->setMemoryEffects (MemoryEffects::inaccessibleMemOnly ()
                                 | MemoryEffects::argMemOnly (ModRefInfo::Ref));
    }

    /* While a program is written, the numbers help more than small code.  */
    if (s->kind == s_bound && options.level <= l_dev && target.haslibc
        && !target.iswindows && !isown)
    {
        auto tell = e.m.getOrInsertFunction (
            INDEX,
            FunctionType::get (e.b.getVoidTy (), { e.word, e.word }, false));

        if (auto *f = dyn_cast<Function> (tell.getCallee ()); f && f->empty ())
            f->setVisibility (GlobalValue::HiddenVisibility);

        e.b.CreateCall (tell, { operand (e, s->a), operand (e, s->b) });
    }

    e.b.CreateCall (
        stop, { e.b.CreateConstGEP1_32 (e.b.getInt32Ty (), texts, e.check) });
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

    check (e, e.b.CreateExtractValue (both, 1), s, false);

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

    /* The same bytes as another number.  */
    if (s->op)
        return e.b.CreateBitCast (v, to);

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

    if (isfat (t) && isfat (from))
        return v;

    if (isfat (t))
    {
        /* An array becomes a slice.  */
        return both (e, v, wordof (e, types.at[a->of].value));
    }

    return isfat (from) ? half (e, v, 0) : v;
}
