/* stmt.cc - Calls, and all other statements.

   Part of the Melo project, under the MIT License.
   SPDX-License-Identifier: MIT.  */

#include "llvm/emit.h"

/* Call the function of S and return its result.  A large one goes to its place.
 */
static Value *
call (emitter_t &e, const stmt_t *s)
{
    const mir_t *m = e.mir;
    const instinfo_t *x = insts.at + s->fn;
    list_t params = x->params;
    type_t of = x->result;
    uint32_t count = countof (params);
    Function *f = nullptr;
    Value *to = nullptr, *what;
    FunctionType *shape;

    if (s->fn)
    {
        what = f = declare (e, s->fn);
        shape = f->getFunctionType ();
    }
    else
    {
        params = types.at[baseof (opndtype (m, s->a))].args;
        count = countof (params) - 1;
        of = itemof (params, count);
        shape = shapeof (e, params, count, of, s->op);

        if (s->op)
        {
            /* The functions are behind what all tables have.  */
            uint64_t i
                = m->constants.at[indexof (s->a)].bits + (uint64_t)tablehead;
            Value *table = half (e, operand (e, m->lists.at[s->list + 1]), 1);
            auto *v = e.b.CreateAlignedLoad (e.b.getPtrTy (),
                                             offset (e, table, i * target.word),
                                             Align (target.word));

            v->setMetadata (LLVMContext::MD_invariant_load,
                            MDNode::get (e.c, {}));
            v->setMetadata (LLVMContext::MD_nonnull, MDNode::get (e.c, {}));
            alwaysset (v);
            what = v;
        }
        else
            what = operand (e, s->a);
    }

    SmallVector<Value *> args;
    Type *result = resultof (e, of);

    if (!result && layout (of)->size)
        args.push_back (to = address (e, s->dst));

    for (uint32_t i = 0; i < count; i++)
    {
        type_t t = itemof (params, i);
        opnd_t o = m->lists.at[s->list + 1 + i];

        if (!layout (t)->size)
            continue;

        Value *v = operand (e, o);
        parts_t all = partsof_ (e, t);

        if (!all.empty ())
        {
            for (const part_t &p : all)
                if (!isscalar (t))
                    args.push_back (loadpart (e, t, p, v));

            if (!isscalar (t))
                continue;
        }
        else if (kindof (o) != v_move || m->places.at[indexof (o)].n)
        {
            /* The function owns what it gets.  */
            Value *own = memory (e, t);

            copy (e, t, v, own);
            v = own;
        }

        if (isfat (t))
        {
            args.push_back (half (e, v, 0));

            /* The function of an object knows its type.  */
            if (i || !s->op)
                args.push_back (half (e, v, 1));
        }
        else
            args.push_back (v);
    }

    /* What `...` takes.  */
    for (uint32_t i = count; !s->op && f && i < m->lists.at[s->list]; i++)
        args.push_back (operand (e, m->lists.at[s->list + 1 + i]));

    CallInst *c = e.b.CreateCall (shape, what, args);

    if (f && f->getFunctionType () == shape)
    {
        c->setAttributes (f->getAttributes ());
        c->setCallingConv (f->getCallingConv ());
    }
    else
        c->setAttributes (factsof (e, params, count, of, s->op, true, false));

    if (!s->dst || to || !result)
        return nullptr;

    if (isscalar (of))
        return c;

    scatter (e, of, c, address (e, s->dst));

    return nullptr;
}

/* Return what tells the variant of the T at AT, or set it to V.  It can be in a
   field of any type, so nothing tells LLVM which.  */
static Value *
rawtag (emitter_t &e, type_t t, Value *at, uint64_t v, bool isset)
{
    const typeinfo_t *x = layout (t);
    type_t as = x->niche ? niches.at[x->niche].as : tagof (t);
    bool ispointer = types.at[as].kind != t_int;
    unsigned bits = ispointer ? target.word * 8 : types.at[as].bits;
    Type *type = ispointer ? static_cast<Type *> (e.b.getPtrTy ())
                           : e.b.getIntNTy (bits);
    Align align = commonAlignment (alignof_ (e, t, at), x->tagat);

    at = offset (e, at, x->tagat);

    if (!isset)
    {
        LoadInst *v = e.b.CreateAlignedLoad (type, at, align);

        alwaysset (v);

        return v;
    }

    e.b.CreateAlignedStore (
        ispointer
            ? static_cast<Value *> (ConstantPointerNull::get (e.b.getPtrTy ()))
            : ConstantInt::get (e.c, APInt (bits, v, false, true)),
        at, align);

    return nullptr;
}

/* Make the T at AT one of variant V.  */
static void
settag (emitter_t &e, type_t t, uint32_t v, Value *at)
{
    uint64_t is;

    layout (t);

    if (tagfor (t, v, &is))
        rawtag (e, t, at, is, true);
}

/* Return the number of the variant of the T at AT.  */
static Value *
gettag (emitter_t &e, type_t t, Value *at)
{
    const typeinfo_t *x = layout (t);
    uint32_t n = countof (x->fields);
    auto *type = cast<IntegerType> (typeof_ (e, tagof (t)));
    Value *is = rawtag (e, t, at, 0, false);

    if (!x->niche)
    {
        uint32_t most = 0;

        each (k, x->numbers)
            most = std::max (most, k);

        auto *load = cast<LoadInst> (is);

        if (most < type->getBitMask ())
            within (load,
                    ConstantRange (APInt (type->getBitWidth (), 0),
                                   APInt (type->getBitWidth (), most + 1)));

        return is;
    }

    const niche_t *s = niches.at + x->niche;

    type_t as = baseof (s->as);

    /* All numbers of the part are below those that it never has.  */
    if (types.at[as].kind == t_int && !types.at[as].issigned
        && s->first + (n - 1) > s->first
        && s->first + (n - 1) <= (uint64_t)typemax (as))
        within (cast<LoadInst> (is),
                ConstantRange (APInt (types.at[as].bits, 0),
                               APInt (types.at[as].bits, s->first + n - 1)));

    auto number = [&] (uint32_t v) -> Value *
    {
        return ConstantInt::get (type, itemof (x->numbers, v));
    };

    if (is->getType ()->isPointerTy ())
        return e.b.CreateSelect (e.b.CreateIsNull (is), number (1 - s->big),
                                 number (s->big));

    unsigned bits = is->getType ()->getIntegerBitWidth ();
    Value *first = ConstantInt::get (e.c, APInt (bits, s->first, false, true));

    if (n == 2)
        return e.b.CreateSelect (e.b.CreateICmpEQ (is, first),
                                 number (1 - s->big), number (s->big));

    /* The others have numbers without a gap, but for the large one.  */
    Value *k = e.b.CreateSub (is, first);
    Value *isother
        = e.b.CreateICmpULT (k, ConstantInt::get (k->getType (), n - 1));
    Value *v = e.b.CreateZExtOrTrunc (k, type);

    if (s->big < n - 1)
        v = e.b.CreateAdd (
            v,
            e.b.CreateZExt (
                e.b.CreateICmpUGE (v, ConstantInt::get (type, s->big)), type));

    return e.b.CreateSelect (isother, v, number (s->big));
}

/* Return whether O is what part I of S will be, so that it is there already. */
static bool
isthere (const mir_t *m, const stmt_t *s, uint32_t i, opnd_t o)
{
    if (kindof (o) == v_const)
        return false;

    const place_t *a = m->places.at + s->dst, *b = m->places.at + indexof (o);
    bool isenum = types.at[baseof (a->type)].kind == t_enum;

    if (a->local != b->local || b->n != a->n + isenum + 1)
        return false;

    const proj_t *p = m->projs.at + a->first, *q = m->projs.at + b->first;

    for (uint32_t k = 0; k < a->n; k++)
        if (p[k].kind != q[k].kind || p[k].a != q[k].a)
            return false;

    return (!isenum || (q[a->n].kind == p_variant && q[a->n].a == s->op))
           && q[b->n - 1].kind == p_field && q[b->n - 1].a == i;
}

/* Write the parts of S.  */
static void
make (emitter_t &e, const stmt_t *s)
{
    const uint32_t *list = e.mir->lists.at + s->list;
    type_t t = baseof (e.mir->places.at[s->dst].type);
    const typeinfo_t *x = layout (t);

    if (isfat (t))
    {
        write (e, s->dst, both (e, operand (e, list[1]), operand (e, list[2])));

        return;
    }

    Value *at = address (e, s->dst), *all = nullptr;

    if (x->kind == t_enum)
    {
        all = at;
        at = offset (e, at, itemof (x->places, s->op));
        x = layout (itemof (x->fields, s->op));
    }

    for (uint32_t i = 0; i < list[0]; i++)
    {
        type_t of = x->kind == t_array ? x->of : itemof (x->fields, i);
        const typeinfo_t *y = layout (of);

        if (!y->size || !list[i + 1] || isthere (e.mir, s, i, list[i + 1]))
            continue;

        Value *to = offset (
            e, at, x->kind == t_array ? i * y->size : itemof (x->places, i));
        Value *v = operand (e, list[i + 1]);

        if (x->ispacked)
            e.loose.insert (to);

        if (isscalar (of))
            storeto (e, of, v, to);
        else
            copy (e, of, v, to);
    }

    if (all)
        settag (e, t, s->op, all);
}

/* Set all elements of the array of S.  */
static void
fill (emitter_t &e, const stmt_t *s)
{
    type_t t = baseof (e.mir->places.at[s->dst].type);
    const typeinfo_t *x = layout (t), *y = layout (x->of);
    Value *at = address (e, s->dst), *v = operand (e, s->a);

    /* The caller of `unset` sets what it reads.  */
    if (!x->size || s->op)
        return;

    if (iszero (v) || (isscalar (x->of) && y->size == 1))
    {
        Value *byte = iszero (v)
                          ? e.b.getInt8 (0)
                          : e.b.CreateIntCast (v, e.b.getInt8Ty (), false);

        e.b.CreateMemSet (at, byte, x->size, Align (x->align));

        return;
    }

    type_t of;

    if (uint32_t n = lanesof (t, &of); n && n * y->size <= 64 && of == x->of)
    {
        e.b.CreateAlignedStore (e.b.CreateVectorSplat (n, v), at,
                                alignof_ (e, t, at));

        return;
    }

    BasicBlock *from = e.b.GetInsertBlock ();
    BasicBlock *body = BasicBlock::Create (e.c, "", e.f);
    BasicBlock *end = BasicBlock::Create (e.c, "", e.f);

    e.b.CreateBr (body);
    e.b.SetInsertPoint (body);

    PHINode *i = e.b.CreatePHI (e.word, 2);
    Value *to = element (e, y->size, at, i);

    if (isscalar (x->of))
        storeto (e, x->of, v, to);
    else
        copy (e, x->of, v, to);

    Value *next = e.b.CreateNUWAdd (i, wordof (e, 1));

    i->addIncoming (wordof (e, 0), from);
    i->addIncoming (next, body);
    e.b.CreateCondBr (e.b.CreateICmpEQ (next, wordof (e, x->value)), end, body);
    e.b.SetInsertPoint (end);
}

/* Drop what is in the place of S.  */
static void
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

    Function *f = declare (e, s->fn);

    e.b.CreateCall (f, { address (e, s->place) })
        ->setCallingConv (f->getCallingConv ());

    if (end)
    {
        e.b.CreateBr (end);
        e.b.SetInsertPoint (end);
    }
}

/* Return the number of the Ordering of A and B, which are a T.  */
static Value *
order (emitter_t &e, type_t t, Value *a, Value *b)
{
    Type *byte = e.b.getInt8Ty ();

    if (types.at[t].kind == t_float)
        return e.b.CreateSelect (e.b.CreateFCmpOLT (a, b), e.b.getInt8 (0),
                                 e.b.CreateSelect (e.b.CreateFCmpOEQ (a, b),
                                                   e.b.getInt8 (1),
                                                   e.b.getInt8 (2)));

    if (a->getType ()->isPointerTy ())
    {
        a = e.b.CreatePtrToInt (a, e.word);
        b = e.b.CreatePtrToInt (b, e.word);
    }

    Value *v = e.b.CreateIntrinsic (types.at[t].issigned ? Intrinsic::scmp
                                                         : Intrinsic::ucmp,
                                    { byte, a->getType () }, { a, b });

    return e.b.CreateAdd (v, e.b.getInt8 (1));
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

        if (s->op == o_cmp)
        {
            /* An Ordering is an enum, and lies in memory.  */
            storeto (e, ty_u8, order (e, of, a, b), address (e, s->dst));
            break;
        }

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

        if (!isunsized (kind))
            write (e, s->dst, address (e, s->place));
        else if (p->n == 1 && m->locals.at[p->local].isvalue)
            write (e, s->dst, e.locals[p->local]);
        else
            write (e, s->dst, loadfrom (e, t, address (e, s->place, 1)));
        break;
    }

    case s_len:
    {
        /* Of an object, it is the address of its table.  */
        Value *n = half (e, operand (e, s->a), 1);

        write (e, s->dst,
               n->getType ()->isPointerTy () ? e.b.CreatePtrToInt (n, e.word)
                                             : n);
        break;
    }

    case s_make:
        make (e, s);
        break;

    case s_fill:
        fill (e, s);
        break;

    case s_tag:
        write (e, s->dst,
               gettag (e, baseof (m->places.at[s->place].type),
                       address (e, s->place)));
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
        Value *at = element (e, layout (of)->size, half (e, a, 0), n);

        write (e, s->dst, both (e, at, e.b.CreateNUWSub (high, n)));
        break;
    }

    case s_check:
        check (e, operand (e, s->a), s);
        break;

    case s_assume:
        e.b.CreateAssumption (operand (e, s->a));
        break;

    case s_bound:
        check (e, e.b.CreateICmpULT (operand (e, s->a), operand (e, s->b)), s);
        break;

    case s_math:
        write (e, s->dst, mathof (e, s));
        break;

    case s_does:
        does (e, s);
        break;

    case s_lanes:
        lanes (e, s);
        break;

    case s_copy:
    {
        /* The fast way of LLVM to make code only knows the function.  */
        bool isquick = options.level <= l_dev && target.haslibc;
        Value *count = operand (e, m->lists.at[s->list + 1]);

        if (s->op)
        {
            Value *to = operand (e, s->b), *byte = operand (e, s->a);

            if (isquick)
                callto (
                    e, "memset", e.b.getPtrTy (),
                    { to, e.b.CreateZExt (byte, e.b.getInt32Ty ()), count });
            else
                e.b.CreateMemSet (to, byte, count, MaybeAlign ());
            break;
        }

        const typeinfo_t *of
            = layout (types.at[baseof (opndtype (m, s->a))].of);
        Value *n = operand (e, m->lists.at[s->list + 1]);
        MaybeAlign align (of->align);

        /* No area has more bytes than a word can count.  */
        n = e.b.CreateMul (n, wordof (e, of->size), "", true, true);

        /* The fast way of LLVM to make code only knows the function.  */
        if (options.level > l_dev || !target.haslibc)
            e.b.CreateMemMove (operand (e, s->b), align, operand (e, s->a),
                               align, n);
        else
            callto (e, "memmove", e.b.getPtrTy (),
                    { operand (e, s->b), operand (e, s->a), n });
        break;
    }

    case s_compare:
        write (e, s->dst,
               callto (e, "memcmp", e.b.getInt32Ty (),
                       { operand (e, s->a), operand (e, s->b),
                         operand (e, m->lists.at[s->list + 1]) }));
        break;

    case s_atomic:
        atomic (e, s);
        break;

    case s_asm:
        assembly (e, s);
        break;

    case s_drop:
        drop (e, s);
        break;
    }
}
