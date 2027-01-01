/* lanes.cc - Computes with arrays of numbers.

   Part of the Melo project, under the MIT License.
   SPDX-License-Identifier: MIT

   An array is in memory, as all that is no scalar.  It is read as a vector
   and written as one, and LLVM leaves out the memory between two operations.
   It also splits vectors that are longer than those of the processor.  */

#include "llvm/emit.h"

/* Return the numbers of O, as a vector of N if it only is one number.  */
static Value *
vectorof (emitter_t &e, opnd_t o, uint32_t n)
{
    type_t t = baseof (opndtype (e.mir, o)), of;
    uint32_t count = lanesof (t, &of);
    Value *v = operand (e, o);

    if (isscalar (t))
        return e.b.CreateVectorSplat (n, v);

    bool isbool = of == ty_bool;
    Type *one = isbool ? e.b.getInt8Ty () : typeof_ (e, of);

    v = e.b.CreateAlignedLoad (FixedVectorType::get (one, count), v,
                               alignof_ (e, t, v));

    return isbool ? e.b.CreateTrunc (
                        v, FixedVectorType::get (e.b.getInt1Ty (), count), "",
                        true)
                  : v;
}

/* Return A op B for two vectors of floats, as `min` and `max` have it.  */
static Value *
leastfloat (emitter_t &e, bool isleast, Value *a, Value *b)
{
    Value *is = e.b.CreateOr (isleast ? e.b.CreateFCmpOLT (a, b)
                                      : e.b.CreateFCmpOGT (a, b),
                              e.b.CreateFCmpUNO (b, b));

    return e.b.CreateSelect (is, a, b);
}

/* End the program if one of the bits in OVER is set.  */
static void
noneof (emitter_t &e, const stmt_t *s, Value *over)
{
    if (s->check == x_checked)
        check (e,
               over->getType ()->isVectorTy () ? e.b.CreateOrReduce (over)
                                               : over,
               s, false);
}

/* Return what Q makes of A and B, vectors of OF.  */
static Value *
one (emitter_t &e, const stmt_t *s, native q, type_t of, Value *a, Value *b)
{
    bool isfloat = types.at[of].kind == t_float;
    bool issigned = types.at[of].issigned;
    Type *type = a->getType ();
    stmt_t x = {};

    if (q >= q_add_wrap && q <= q_mul_wrap)
    {
        x.op = q - q_add_wrap + o_addw;

        return integers (e, &x, of, a, b);
    }

    if (q >= q_add && q <= q_ge)
    {
        x.op = q - q_add + o_add;

        if (isfloat)
            return floats (e, x.op, a, b);

        if (q <= q_mul)
        {
            Value *both = directof (e, q - q_add + q_add_over, a, b, issigned);

            noneof (e, s, e.b.CreateExtractValue (both, 1));

            return e.b.CreateExtractValue (both, 0);
        }

        /* The smallest number divided by -1.  */
        if (issigned && (q == q_div || q == q_rem))
            noneof (
                e, s,
                e.b.CreateAnd (
                    e.b.CreateICmpEQ (
                        a, ConstantInt::get (type, APInt::getSignedMinValue (
                                                       types.at[of].bits))),
                    e.b.CreateICmpEQ (b, Constant::getAllOnesValue (type))));

        return integers (e, &x, of, a, b);
    }

    Value *none = Constant::getNullValue (type);

    switch (q)
    {
    case q_neg:
        return isfloat ? e.b.CreateFNeg (a) : one (e, s, q_sub, of, none, a);
    case q_not:
        return e.b.CreateNot (a);
    case q_abs:
        if (isfloat)
            return e.b.CreateUnaryIntrinsic (Intrinsic::fabs, a);

        noneof (e, s,
                e.b.CreateICmpEQ (
                    a, ConstantInt::get (type, APInt::getSignedMinValue (
                                                   types.at[of].bits))));

        return e.b.CreateBinaryIntrinsic (Intrinsic::abs, a, e.b.getFalse ());
    case q_min:
    case q_max:
        if (isfloat)
            return leastfloat (e, q == q_min, a, b);
        /* Fall through.  */
    default:
        return directof (e, q, a, b, issigned);
    }
}

/* Return the numbers of V from AT on, N of them.  */
static Value *
some (emitter_t &e, Value *v, uint32_t at, uint32_t n)
{
    SmallVector<int> which;

    for (uint32_t i = 0; i < n; i++)
        which.push_back (at + i);

    return e.b.CreateShuffleVector (v, which);
}

/* Return the one number that Q makes of V, N of the type OF.  */
static Value *
together (emitter_t &e, const stmt_t *s, type_t of, uint32_t n, Value *v)
{
    const typeinfo_t *x = types.at + of;
    bool isleast = s->op == q_least;

    if (x->kind == t_bool)
        return isleast ? e.b.CreateAndReduce (v) : e.b.CreateOrReduce (v);

    if (x->kind == t_int && s->op >= q_least)
        return isleast ? e.b.CreateIntMinReduce (v, x->issigned)
                       : e.b.CreateIntMaxReduce (v, x->issigned);

    /* All of them always fit into a number of twice the size.  */
    if (x->kind == t_int && s->op == q_sum)
    {
        Type *wide = e.b.getIntNTy (2 * x->bits), *type = v->getType ();
        Type *all = type->getWithNewType (wide);
        Value *sum = e.b.CreateAddReduce (
            x->issigned ? e.b.CreateSExt (v, all) : e.b.CreateZExt (v, all));
        Value *to = e.b.CreateTrunc (sum, type->getScalarType ());
        Value *back = x->issigned ? e.b.CreateSExt (to, wide)
                                  : e.b.CreateZExt (to, wide);

        noneof (e, s, e.b.CreateICmpNE (sum, back));

        return to;
    }

    native q = s->op == q_sum       ? q_add
               : s->op == q_product ? q_mul
               : isleast            ? q_min
                                    : q_max;

    while (n > 1)
    {
        uint32_t half = n / 2;
        Value *all
            = one (e, s, q, of, some (e, v, 0, half), some (e, v, half, half));

        if (n % 2)
            all = e.b.CreateInsertElement (
                all,
                e.b.CreateExtractElement (one (e, s, q, of, some (e, all, 0, 1),
                                               some (e, v, n - 1, 1)),
                                          uint64_t (0)),
                uint64_t (0));

        v = all;
        n = half;
    }

    return e.b.CreateExtractElement (v, uint64_t (0));
}

/* Return V, vectors of the type FROM, as numbers of the type TO.  */
static Value *
castall (emitter_t &e, type_t from, type_t to, Value *v)
{
    const typeinfo_t *a = types.at + from, *b = types.at + to;
    Type *type = v->getType ()->getWithNewType (typeof_ (e, to));

    if (a->kind == t_float && b->kind == t_float)
        return e.b.CreateFPCast (v, type);

    if (b->kind == t_float)
        return a->issigned ? e.b.CreateSIToFP (v, type)
                           : e.b.CreateUIToFP (v, type);

    if (a->kind == t_float)
        return e.b.CreateIntrinsic (b->issigned ? Intrinsic::fptosi_sat
                                                : Intrinsic::fptoui_sat,
                                    { type, v->getType () }, { v });

    return e.b.CreateIntCast (v, type, a->issigned);
}

/* Return the numbers of V, which has N, at the COUNT places that S has.  */
static Value *
shuffled (emitter_t &e, const stmt_t *s, Value *v, uint32_t n, uint32_t count)
{
    SmallVector<Value *> which;
    SmallVector<int> known;

    if (kindof (s->b) == v_const)
    {
        const constant_t *c = e.mir->constants.at + indexof (s->b);

        for (uint32_t i = 0; c->kind == c_blob && i < count; i++)
        {
            uint64_t at = 0;

            memcpy (&at, (const char *)blobs.at[c->a].at + i * target.word,
                    target.word);

            if (at < n)
                known.push_back (at);
        }

        if (known.size () == count)
            return e.b.CreateShuffleVector (v, known);
    }

    /* LLVM makes one instruction of these, too, if it finds out the places.  */
    Value *from = operand (e, s->b), *over = e.b.getFalse ();
    Value *to = PoisonValue::get (
        FixedVectorType::get (v->getType ()->getScalarType (), count));

    for (uint32_t i = 0; i < count; i++)
    {
        which.push_back (
            loadfrom (e, ty_usize, offset (e, from, i * target.word)));
        over = e.b.CreateOr (over, e.b.CreateICmpUGE (which[i], wordof (e, n)));
    }

    noneof (e, s, over);

    for (uint32_t i = 0; i < count; i++)
        to = e.b.CreateInsertElement (
            to, e.b.CreateExtractElement (v, which[i]), uint64_t (i));

    return to;
}

void
lanes (emitter_t &e, const stmt_t *s)
{
    const mir_t *m = e.mir;
    type_t t = m->places.at[s->dst].type, of, as;
    uint32_t n = lanesof (baseof (opndtype (m, s->a)), &of);
    uint32_t count = lanesof (baseof (t), &as);
    Value *a = vectorof (e, s->a, n), *v;

    if (s->op >= q_sum && s->op <= q_most)
        v = together (e, s, of, n, a);
    else if (s->op == q_mask)
    {
        v = e.b.CreateBitCast (a, e.b.getIntNTy (n));

        /* The first number is the highest bit there.  */
        if (target.isbig)
            v = e.b.CreateUnaryIntrinsic (Intrinsic::bitreverse, v);

        v = e.b.CreateZExt (v, typeof_ (e, t));
    }
    else if (s->op == q_cast)
        v = castall (e, of, as, a);
    else if (s->op == q_shuffle)
        v = shuffled (e, s, a, n, count);
    else if (s->op == q_pick)
        v = e.b.CreateSelect (a, vectorof (e, s->b, n),
                              vectorof (e, m->lists.at[s->list + 1], n));
    else
        v = one (e, s, native (s->op), of, a,
                 s->b ? vectorof (e, s->b, n) : nullptr);

    if (isscalar (t))
    {
        write (e, s->dst, v);

        return;
    }

    if (as == ty_bool)
        v = e.b.CreateZExt (v,
                            v->getType ()->getWithNewType (e.b.getInt8Ty ()));

    Value *to = address (e, s->dst);

    e.b.CreateAlignedStore (v, to, alignof_ (e, t, to));
}
