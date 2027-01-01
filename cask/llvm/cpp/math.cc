/* math.cc - The functions of the compiler that a processor has: `__clz`.

   Part of the Melo project, under the MIT License.
   SPDX-License-Identifier: MIT

   LLVM knows each of them.  Where a processor has none for a float, it would
   call the library for mathematics, which programs do not have, so
   `expandrounds` computes these from others.  */

/* These come first, as our macros would change them.  */
#include "llvm/CodeGen/TargetLowering.h"
#include "llvm/CodeGen/TargetSubtargetInfo.h"
#include "llvm/IR/InstIterator.h"
#include "llvm/IR/IntrinsicsAArch64.h"
#include "llvm/IR/IntrinsicsX86.h"
#include <cmath>

#include "emit.h"

/* The functions that LLVM has as they are, without and with a sign.  */
static const struct
{
    native q;
    Intrinsic::ID id, withsign;
    bool istwice; /* The first number comes two times.  */
} direct[] = {

#define same(q, id) { q, Intrinsic::id, Intrinsic::id, false }
#define both(q, id, withsign) { q, Intrinsic::id, Intrinsic::withsign, false }
    same (q_bswap, bswap),
    same (q_bitrev, bitreverse),
    { q_rotl, Intrinsic::fshl, Intrinsic::fshl, true },
    { q_rotr, Intrinsic::fshr, Intrinsic::fshr, true },
    same (q_pext, pext),
    same (q_pdep, pdep),
    same (q_clmul, clmul),
    both (q_add_over, uadd_with_overflow, sadd_with_overflow),
    both (q_sub_over, usub_with_overflow, ssub_with_overflow),
    both (q_mul_over, umul_with_overflow, smul_with_overflow),
    both (q_add_sat, uadd_sat, sadd_sat),
    both (q_sub_sat, usub_sat, ssub_sat),
    both (q_min, umin, smin),
    both (q_max, umax, smax),
    same (q_sign, copysign),
    same (q_sqrt, sqrt),
    same (q_floor, floor),
    same (q_ceil, ceil),
    same (q_trunc, trunc),
    same (q_round, round),
    same (q_even, roundeven),
#undef same
#undef both
};

Value *
directof (emitter_t &e, uint8_t q, Value *a, Value *b, bool issigned)
{
    for (const auto &x : direct)
        if (x.q == q)
        {
            Intrinsic::ID id = issigned ? x.withsign : x.id;

            return x.istwice ? e.b.CreateIntrinsic (id, { a->getType () },
                                                    { a, a, b })
                   : b       ? e.b.CreateBinaryIntrinsic (id, a, b)
                             : e.b.CreateUnaryIntrinsic (id, a);
        }

    return nullptr;
}

Value *
mathof (emitter_t &e, const stmt_t *s)
{
    Value *a = operand (e, s->a), *b = s->b ? operand (e, s->b) : nullptr;
    Type *of = a->getType (), *to = typeof_ (e, e.mir->places.at[s->dst].type);
    bool issigned = types.at[baseof (opndtype (e.mir, s->a))].issigned;

    auto one = [&] (Intrinsic::ID id)
    {
        return e.b.CreateUnaryIntrinsic (id, a);
    };
    auto two = [&] (Intrinsic::ID id, Intrinsic::ID withsign)
    {
        return e.b.CreateBinaryIntrinsic (issigned ? withsign : id, a, b);
    };
    auto counted = [&] (Intrinsic::ID id)
    {
        return e.b.CreateZExtOrTrunc (
            e.b.CreateIntrinsic (id, { of },
                                 { a, e.b.getInt1 (s->sure & sure_some) }),
            to);
    };

    if (Value *v = directof (e, s->op, a, b, issigned))
    {
        if (s->op < q_add_over || s->op > q_mul_over)
            return v;

        e.over = v;

        return e.b.CreateExtractValue (v, 1);
    }

    /* The least number if V is below zero, and the most otherwise.  */
    auto closest = [&] (Value *v) -> Value *
    {
        unsigned bits = of->getIntegerBitWidth ();

        if (!issigned)
            return ConstantInt::get (of, APInt::getMaxValue (bits));

        return e.b.CreateSelect (
            e.b.CreateIsNeg (v),
            ConstantInt::get (of, APInt::getSignedMinValue (bits)),
            ConstantInt::get (of, APInt::getSignedMaxValue (bits)));
    };

    switch (s->op)
    {
    case q_clz:
        return counted (Intrinsic::ctlz);
    case q_ctz:
        return counted (Intrinsic::cttz);
    case q_popcnt:
        return e.b.CreateZExtOrTrunc (one (Intrinsic::ctpop), to);
    case q_mul_high:
    {
        unsigned bits = of->getIntegerBitWidth ();
        Type *wide = e.b.getIntNTy (2 * bits);
        auto widened = [&] (Value *v)
        {
            return issigned ? e.b.CreateSExt (v, wide)
                            : e.b.CreateZExt (v, wide);
        };

        return e.b.CreateTrunc (
            e.b.CreateLShr (e.b.CreateNoWrapBinOp (Instruction::Mul,
                                                   widened (a), widened (b),
                                                   !issigned, issigned),
                            bits),
            of);
    }
    case q_mul_sat:
    {
        /* Not all processors have the function of LLVM for this.  */
        Value *all = two (Intrinsic::umul_with_overflow,
                          Intrinsic::smul_with_overflow);

        return e.b.CreateSelect (e.b.CreateExtractValue (all, 1),
                                 closest (e.b.CreateXor (a, b)),
                                 e.b.CreateExtractValue (all, 0));
    }
    case q_shl_sat:
    {
        unsigned bits = of->getIntegerBitWidth ();
        Value *isshort = e.b.CreateICmpULT (b, ConstantInt::get (of, bits));
        Value *by = e.b.CreateSelect (isshort, b, ConstantInt::get (of, 0));
        Value *all = e.b.CreateShl (a, by);
        Value *back
            = issigned ? e.b.CreateAShr (all, by) : e.b.CreateLShr (all, by);

        /* A zero stays one, however far it goes.  */
        return e.b.CreateSelect (
            e.b.CreateOr (e.b.CreateAnd (isshort, e.b.CreateICmpEQ (back, a)),
                          e.b.CreateIsNull (a)),
            all, closest (a));
    }
    case q_abs:
        if (of->isIntegerTy ())
            return e.b.CreateIntrinsic (
                Intrinsic::abs, { of },
                { a, e.b.getInt1 (s->sure & sure_nsw) });

        return one (Intrinsic::fabs);
    default:
        return e.b.CreateIntrinsic (Intrinsic::expect, { of },
                                    { a, e.b.getInt1 (s->op == q_likely) });
    }
}

void
does (emitter_t &e, const stmt_t *s)
{
    switch (s->op)
    {
    case q_trap:
        e.b.CreateIntrinsic (Intrinsic::trap, {});
        break;

    case q_panic:
    {
        Value *text = operand (e, s->a);
        Function *stop = callto (e, SAID, e.b.getVoidTy (),
                                 { e.b.CreateExtractValue (text, 0),
                                   e.b.CreateExtractValue (text, 1) })
                             ->getCalledFunction ();

        stop->setVisibility (GlobalValue::HiddenVisibility);
        stop->setDoesNotReturn ();
        stop->addFnAttr (Attribute::Cold);
        break;
    }

    case q_prefetch:
    {
        /* To read it, into the first cache, and no instructions.  */
        Value *at = operand (e, s->a);

        e.b.CreateIntrinsic (
            Intrinsic::prefetch, { at->getType () },
            { at, e.b.getInt32 (0), e.b.getInt32 (3), e.b.getInt32 (1) });
        break;
    }

    case q_pause:
        /* Others wait without a word to the processor.  */
        if (target.isx86)
            e.b.CreateIntrinsic (Intrinsic::x86_sse2_pause, {});
        else if (target.object == em_aarch64)
            e.b.CreateIntrinsic (Intrinsic::aarch64_hint, { e.b.getInt32 (1) });
        break;

    case q_break:
        e.b.CreateIntrinsic (Intrinsic::debugtrap, {});
        break;

    case q_caller:
    case q_frame:
        write (e, s->dst,
               e.b.CreatePtrToInt (
                   s->op == q_caller
                       ? e.b.CreateIntrinsic (Intrinsic::returnaddress,
                                              { e.b.getPtrTy () },
                                              { e.b.getInt32 (0) })
                       : e.b.CreateIntrinsic (Intrinsic::frameaddress,
                                              { e.b.getPtrTy () },
                                              { e.b.getInt32 (0) }),
                   e.word));
        break;

    case q_cycles:
        /* Only a system can read the first counter of most processors.  */
        write (e, s->dst,
               e.b.CreateIntrinsic (target.isx86 ? Intrinsic::readcyclecounter
                                                 : Intrinsic::readsteadycounter,
                                    {}));
        break;
    }
}

/* Return the integer that X becomes with ID, computed from other operations.
   A float above HIGH has no fraction, and integers hold all below it.  */
static Value *
roundedby (IRBuilder<> &b, Intrinsic::ID id, Value *x)
{
    Type *type = x->getType ();
    Type *of = type->getScalarType ();
    unsigned digits = of->getFPMantissaWidth ();
    Type *whole = type->getWithNewType (
        b.getIntNTy (of->isX86_FP80Ty () ? 64 : of->getPrimitiveSizeInBits ()));
    Value *high = ConstantFP::get (type, std::ldexp (1.0, (int)digits - 1));
    Value *one = ConstantFP::get (type, 1.0),
          *half = ConstantFP::get (type, .5);
    Value *size = b.CreateUnaryIntrinsic (Intrinsic::fabs, x);
    Value *v;

    if (id == Intrinsic::roundeven)
        /* The sum has no place for a fraction, and rounds it to even.  */
        v = b.CreateFSub (b.CreateFAdd (size, high), high);
    else
    {
        v = b.CreateSIToFP (b.CreateFPToSI (b.CreateFreeze (x), whole), type);

        if (id == Intrinsic::floor)
            v = b.CreateSelect (b.CreateFCmpOGT (v, x), b.CreateFSub (v, one),
                                v);
        else if (id == Intrinsic::ceil)
            v = b.CreateSelect (b.CreateFCmpOLT (v, x), b.CreateFAdd (v, one),
                                v);
        else if (id == Intrinsic::round)
        {
            Value *rest
                = b.CreateUnaryIntrinsic (Intrinsic::fabs, b.CreateFSub (x, v));

            v = b.CreateSelect (
                b.CreateFCmpOGE (rest, half),
                b.CreateFAdd (
                    v, b.CreateBinaryIntrinsic (Intrinsic::copysign, one, x)),
                v);
        }
    }

    /* Zero keeps its sign.  What is large or no number stays.  */
    v = b.CreateBinaryIntrinsic (Intrinsic::copysign, v, x);

    return b.CreateSelect (b.CreateFCmpOLT (size, high), v, x);
}

void
expandrounds (Module &m, TargetMachine &tm)
{
    SmallVector<IntrinsicInst *> found;

    for (Function &f : m)
        for (Instruction &i : instructions (f))
            if (auto *x = dyn_cast<IntrinsicInst> (&i))
                found.push_back (x);

    for (IntrinsicInst *x : found)
    {
        Intrinsic::ID id = x->getIntrinsicID ();
        unsigned op = id == Intrinsic::floor       ? ISD::FFLOOR
                      : id == Intrinsic::ceil      ? ISD::FCEIL
                      : id == Intrinsic::trunc     ? ISD::FTRUNC
                      : id == Intrinsic::round     ? ISD::FROUND
                      : id == Intrinsic::roundeven ? ISD::FROUNDEVEN
                                                   : 0;

        if (!op)
            continue;

        const TargetLowering *has
            = tm.getSubtargetImpl (*x->getFunction ())->getTargetLowering ();
        EVT type = EVT::getEVT (x->getType ());

        /* Parts of a vector that is too long for one register.  */
        while (type.isVector () && !has->isTypeLegal (type))
            type = has->getTypeToTransformTo (m.getContext (), type);

        if (has->isTypeLegal (type) && has->isOperationLegalOrCustom (op, type))
            continue;

        IRBuilder<> b (x);

        x->replaceAllUsesWith (roundedby (b, id, x->getArgOperand (0)));
        x->eraseFromParent ();
    }
}
