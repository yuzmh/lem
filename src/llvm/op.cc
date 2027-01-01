/* op.cc - Checks, operators and casts.

   Part of the Melo project, under the MIT License.
   SPDX-License-Identifier: MIT.  */

#include "llvm/IR/InstIterator.h"

#include "llvm/emit.h"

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

    /* The texts are in an object file of their own; see text.c.  */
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

    bool isown = roleof (r_panic) && options.run == run_main;

    /* While a program is written, the numbers help more than small code.  */
    if (s->kind == s_bound && options.level <= l_dev && target.haslibc
        && !target.iswindows && !isown)
        callto (e, INDEX, e.b.getVoidTy (),
                { operand (e, s->a), operand (e, s->b) })
            ->getCalledFunction ()
            ->setVisibility (GlobalValue::HiddenVisibility);

    Function *stop = callto (e, PANIC, e.b.getVoidTy (),
                             { e.b.CreateConstGEP1_32 (e.b.getInt32Ty (), texts,
                                                       e.check) })
                         ->getCalledFunction ();

    e.b.CreateUnreachable ();
    e.b.SetInsertPoint (next);

    if (stop->doesNotReturn ())
        return;

    stop->setVisibility (GlobalValue::HiddenVisibility);
    stop->setDoesNotReturn ();
    stop->setDoesNotThrow ();
    stop->addFnAttr (Attribute::Cold);
    stop->addFnAttr (Attribute::NoInline);

    /* Nobody sees what the program wrote before, unless it has a function of
       its own for this.  */
    if (!isown)
        stop->setMemoryEffects (MemoryEffects::inaccessibleMemOnly ()
                                | MemoryEffects::argMemOnly (ModRefInfo::Ref));
}

/* Return A op B for two integers of the type T.  */
Value *
integers (emitter_t &e, const stmt_t *s, type_t t, Value *a, Value *b)
{
    typedef Instruction::BinaryOps kind_t;

    /* What each operator is without a sign, and with one, in the order of
       their numbers.  */
    static const kind_t kinds[][2] = {
        { Instruction::Add, Instruction::Add },
        { Instruction::Sub, Instruction::Sub },
        { Instruction::Mul, Instruction::Mul },
        { Instruction::UDiv, Instruction::SDiv },
        { Instruction::URem, Instruction::SRem },
        { Instruction::And, Instruction::And },
        { Instruction::Or, Instruction::Or },
        { Instruction::Xor, Instruction::Xor },
        { Instruction::Shl, Instruction::Shl },
        { Instruction::LShr, Instruction::AShr },
    };
    static const CmpInst::Predicate orders[][2] = {
        { CmpInst::ICMP_EQ, CmpInst::ICMP_EQ },
        { CmpInst::ICMP_NE, CmpInst::ICMP_NE },
        { CmpInst::ICMP_ULT, CmpInst::ICMP_SLT },
        { CmpInst::ICMP_ULE, CmpInst::ICMP_SLE },
        { CmpInst::ICMP_UGT, CmpInst::ICMP_SGT },
        { CmpInst::ICMP_UGE, CmpInst::ICMP_SGE },
    };
    static const Intrinsic::ID checked[][2] = {
        { Intrinsic::uadd_with_overflow, Intrinsic::sadd_with_overflow },
        { Intrinsic::usub_with_overflow, Intrinsic::ssub_with_overflow },
        { Intrinsic::umul_with_overflow, Intrinsic::smul_with_overflow },
    };
    bool issigned = types.at[t].issigned, isopen = s->check == x_checked;

    if (s->op >= o_eq && s->op <= o_ge)
    {
        Value *is = e.b.CreateICmp (orders[s->op - o_eq][issigned], a, b);

        if (auto *x = dyn_cast<ICmpInst> (is); x && s->sure & sure_same)
            x->setSameSign ();

        return is;
    }

    bool isnuw = s->sure & sure_nuw, isnsw = s->sure & sure_nsw;

    /* Both come from one instruction if it was asked whether this fits.  */
    if (auto *x = dyn_cast_or_null<WithOverflowInst> (e.over);
        x && s->op >= o_addw && x->getLHS () == a && x->getRHS () == b
        && x->getBinaryOp () == kinds[s->op - o_addw + o_add][0]
        && x->getParent () == e.b.GetInsertBlock ())
        return e.b.CreateExtractValue (x, 0);

    if (s->op >= o_addw)
        return e.b.CreateNoWrapBinOp (kinds[s->op - o_addw + o_add][0], a, b,
                                      isnuw, isnsw);

    if (s->op > o_mul)
    {
        /* The smallest number divided by -1.  */
        if (isopen)
        {
            Value *least = ConstantInt::get (
                e.c, APInt::getSignedMinValue (types.at[t].bits));
            Value *one = ConstantInt::getAllOnesValue (a->getType ());

            check (e,
                   e.b.CreateOr (e.b.CreateICmpNE (a, least),
                                 e.b.CreateICmpNE (b, one)),
                   s);
        }

        if (s->op == o_shl)
            return e.b.CreateShl (a, b, "", isnuw, isnsw);

        /* Without a sign, LLVM has less to do.  */
        return e.b.CreateBinOp (
            kinds[s->op][issigned && !(s->sure & sure_plus)], a, b);
    }

    if (!isopen)
        return e.b.CreateNoWrapBinOp (kinds[s->op][0], a, b, !issigned || isnuw,
                                      issigned || isnsw);

    Value *both
        = e.b.CreateBinaryIntrinsic (checked[s->op - o_add][issigned], a, b);

    Value *isover = e.b.CreateExtractValue (both, 1);

    /* It was asked before the loop whether this can be.  */
    if (s->list)
        isover = e.b.CreateAnd (
            isover, e.b.CreateNot (operand (e, e.mir->lists.at[s->list + 1])));

    check (e, isover, s, false);

    return e.b.CreateExtractValue (both, 0);
}

/* Return A op B for two floats.  */
Value *
floats (emitter_t &e, uint8_t op, Value *a, Value *b)
{
    static const Instruction::BinaryOps kinds[]
        = { Instruction::FAdd, Instruction::FSub, Instruction::FMul,
            Instruction::FDiv, Instruction::FRem };
    static const CmpInst::Predicate orders[]
        = { CmpInst::FCMP_OEQ, CmpInst::FCMP_UNE, CmpInst::FCMP_OLT,
            CmpInst::FCMP_OLE, CmpInst::FCMP_OGT, CmpInst::FCMP_OGE };

    return op >= o_eq ? e.b.CreateFCmp (orders[op - o_eq], a, b)
                      : e.b.CreateBinOp (kinds[op - o_add], a, b);
}

/* Make one operation of each sum in F and a product that only it reads.  LLVM
   finds better vectors then.  Both are still rounded: see `newmachine`.  */
void
pairproducts (emitter_t &e, Function *f)
{
    auto isproduct = [] (Value *v)
    {
        auto *x = dyn_cast<Instruction> (v);

        return x && x->getOpcode () == Instruction::FMul && x->hasOneUse ();
    };

    for (Instruction &i : make_early_inc_range (instructions (f)))
    {
        bool isless = i.getOpcode () == Instruction::FSub;

        if (!isless && i.getOpcode () != Instruction::FAdd)
            continue;

        Value *a = i.getOperand (0), *b = i.getOperand (1);
        bool isfirst = isproduct (a);

        if (!isfirst && !isproduct (b))
            continue;

        auto *by = cast<Instruction> (isfirst ? a : b);
        Value *x = by->getOperand (0), *more = isfirst ? b : a;

        e.b.SetInsertPoint (&i);

        if (isless)
            (isfirst ? more : x) = e.b.CreateFNeg (isfirst ? more : x);

        i.replaceAllUsesWith (
            e.b.CreateIntrinsic (Intrinsic::fmuladd, { i.getType () },
                                 { x, by->getOperand (1), more }));
        i.eraseFromParent ();
        by->eraseFromParent ();
    }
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

    bool isplus = s->sure & sure_plus;

    /* The same bytes as another number.  */
    if (s->op)
        return e.b.CreateBitCast (v, to);

    if (b->kind == t_float)
        return a->kind == t_float       ? e.b.CreateFPCast (v, to)
               : a->issigned && !isplus ? e.b.CreateSIToFP (v, to)
                                        : e.b.CreateUIToFP (v, to, "", isplus);

    if (a->kind == t_float)
        return e.b.CreateIntrinsic (b->issigned ? Intrinsic::fptosi_sat
                                                : Intrinsic::fptoui_sat,
                                    { to, v->getType () }, { v });

    /* The table of an object is a number only in the MIR.  */
    if (v->getType ()->isPointerTy () && to->isPointerTy () && !isfat (from))
        return v;

    if (a->kind == t_int || a->kind == t_bool)
    {
        if (b->kind == t_ptr || b->kind == t_fn)
            return e.b.CreateIntToPtr (v, to);

        if (b->bits < a->bits)
            return e.b.CreateTrunc (v, to, "", s->sure & sure_nuw,
                                    s->sure & sure_nsw);

        return a->issigned && !isplus ? e.b.CreateSExt (v, to)
                                      : e.b.CreateZExt (v, to, "", isplus);
    }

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
