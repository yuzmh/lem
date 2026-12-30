/* type.cc - Types and memory.

   Part of the LEM project, under the MIT License.
   SPDX-License-Identifier: MIT.  */

#include "emit/emit.h"

/* Types.  */

/* Return the type of a T that is a value.  */
Type *
typeof_ (emitter_t &e, type_t t)
{
    t = baseof (t);

    if (isfat (t))
        return StructType::get (e.b.getPtrTy (), e.word);

    switch (types.at[t].kind)
    {
    case t_bool:
        return e.b.getInt1Ty ();
    case t_int:
        return e.b.getIntNTy (types.at[t].bits);
    case t_ref:
    case t_ptr:
    case t_fn:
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
    uint64_t size = layout (t)->size, one = target.word;

    if (isscalar (t))
        return typeof_ (e, t);

    /* Two parts go through two registers, and LLVM follows each one better than
       both as one number.  */
    auto word = [&] (uint64_t at, uint64_t bytes) -> Type *
    {
        /* What an address is made from must not get lost in a number.  */
        if (bytes == one && haspointerat (t, at))
            return e.b.getPtrTy ();

        return e.b.getIntNTy (bytes * 8);
    };

    if (size > one && size <= 2 * one)
        return StructType::get (word (0, one), word (one, size - one));

    return size && size <= one ? word (0, size) : nullptr;
}

/* Return what LLVM can know of each T: a range, or null if all is possible.  */
std::optional<ConstantRange>
rangeof (type_t t)
{
    const typeinfo_t *x = types.at + baseof (t);
    wide_t low, high;

    if ((x->kind != t_int && x->kind != t_bool) || x->bits > 64)
        return std::nullopt;

    limitsof (t, &low, &high);

    if (x->kind == t_bool || (low == typemin (t) && high == typemax (t)))
        return std::nullopt;

    return ConstantRange::getNonEmpty (APInt (x->bits, (uint64_t)low),
                                       APInt (x->bits, (uint64_t)high) + 1);
}

/* Return the largest number of elements behind a fat reference of the type T.
   No object has more bytes than half of all addresses.  */
static uint64_t
mostlength (type_t t)
{
    const typeinfo_t *of = types.at + types.at[baseof (t)].of;
    uint64_t size = of->kind == t_slice ? layout (of->of)->size : 1;

    return mostsize / (size ? size : 1);
}

ConstantRange
lengths (type_t t)
{
    unsigned bits = target.word * 8;

    return ConstantRange (APInt (bits, 0), APInt (bits, mostlength (t) + 1));
}

/* Tell LLVM what V, a scalar T that was loaded, is.  A raw pointer to it may
   have been made from anything, so only references have more to tell.  */
static LoadInst *
known (emitter_t &e, type_t t, LoadInst *v)
{
    const typeinfo_t *x = types.at + baseof (t);
    MDNode *none = MDNode::get (e.c, {});

    v->setMetadata (LLVMContext::MD_noundef, none);

    if (auto range = rangeof (t))
        v->setMetadata (LLVMContext::MD_range,
                        MDBuilder (e.c).createRange (range->getLower (),
                                                     range->getUpper ()));

    if (x->kind == t_ref)
    {
        const typeinfo_t *to = layout (x->of);
        auto number = [&] (uint64_t n)
        {
            return MDNode::get (e.c,
                                ConstantAsMetadata::get (e.b.getInt64 (n)));
        };

        v->setMetadata (LLVMContext::MD_nonnull, none);

        if (to->align > 1)
            v->setMetadata (LLVMContext::MD_align, number (to->align));

        if (to->size && !isfat (t))
            v->setMetadata (LLVMContext::MD_dereferenceable, number (to->size));
    }

    return v;
}

/* Say that I reads or writes a T, and no other scalar.  Two accesses of
   different types never are to the same memory, which lets LLVM keep the
   pointer of a list while it writes elements.  Bytes may be a part of anything.
 */
template <typename I>
static I *
typed (emitter_t &e, type_t t, I *i)
{
    const typeinfo_t *x = types.at + baseof (t);

    if (e.israw || (options.level <= l_dev) || x->kind == t_bool
        || (x->kind == t_int && x->bits == 8))
        return i;

    /* Signed and not is the same.  */
    std::string name = x->kind == t_ref || x->kind == t_ptr || x->kind == t_fn
                           ? "pointer"
                           : (x->kind == t_int ? "i" : "f") + utostr (x->bits);
    MDBuilder b (e.c);
    MDNode *type = b.createTBAAScalarTypeNode (name, b.createTBAARoot ("lem"));

    i->setMetadata (LLVMContext::MD_tbaa,
                    b.createTBAAStructTagNode (type, type, 0));

    return i;
}

Align
alignof_ (emitter_t &e, type_t t, Value *at)
{
    return Align (e.loose.empty () || !e.loose.count (at) ? layout (t)->align
                                                          : 1);
}

/* Return a T that lies at AT.  */
Value *
loadfrom (emitter_t &e, type_t t, Value *at)
{
    Align align = alignof_ (e, t, at);

    if (baseof (t) == ty_bool)
    {
        LoadInst *v = known (
            e, ty_u8, e.b.CreateAlignedLoad (e.b.getInt8Ty (), at, align));

        v->setMetadata (LLVMContext::MD_range, MDBuilder (e.c).createRange (
                                                   APInt (8, 0), APInt (8, 2)));

        return e.b.CreateTrunc (v, e.b.getInt1Ty ());
    }

    if (isfat (t))
    {
        /* Two loads tell more than one of both.  */
        LoadInst *v
            = known (e, t, e.b.CreateAlignedLoad (e.b.getPtrTy (), at, align));
        LoadInst *n = known (
            e, ty_usize,
            e.b.CreateAlignedLoad (e.word, offset (e, at, target.word), align));

        typed (e, t, v);
        typed (e, ty_usize, n);

        if (types.at[baseof (t)].kind == t_ref
            && types.at[types.at[baseof (t)].of].kind != t_dyn)
            n->setMetadata (
                LLVMContext::MD_range,
                MDBuilder (e.c).createRange (lengths (t).getLower (),
                                             lengths (t).getUpper ()));

        return both (e, v, n);
    }

    return typed (
        e, t, known (e, t, e.b.CreateAlignedLoad (typeof_ (e, t), at, align)));
}

/* Return a reference with a length.  */
Value *
both (emitter_t &e, Value *at, Value *n)
{
    Value *v = PoisonValue::get (StructType::get (e.b.getPtrTy (), e.word));

    return e.b.CreateInsertValue (e.b.CreateInsertValue (v, at, 0), n, 1);
}

/* Return part I of the fat reference V.  */
Value *
half (emitter_t &e, Value *v, unsigned i)
{
    /* Mostly it was just put together.  */
    for (auto *x = dyn_cast<InsertValueInst> (v); x;
         x = dyn_cast<InsertValueInst> (x->getAggregateOperand ()))
        if (x->getIndices ()[0] == i)
            return x->getInsertedValueOperand ();

    return e.b.CreateExtractValue (v, i);
}

/* Write the T V to AT.  */
void
storeto (emitter_t &e, type_t t, Value *v, Value *at)
{
    Align align = alignof_ (e, t, at);

    if (isfat (t))
    {
        typed (e, t, e.b.CreateAlignedStore (half (e, v, 0), at, align));
        typed (e, ty_usize,
               e.b.CreateAlignedStore (half (e, v, 1),
                                       offset (e, at, target.word), align));

        return;
    }

    if (baseof (t) == ty_bool)
        v = e.b.CreateZExt (v, e.b.getInt8Ty ());

    typed (e, t, e.b.CreateAlignedStore (v, at, align));
}

/* Copy a T from FROM to TO.  */
void
copy (emitter_t &e, type_t t, Value *from, Value *to)
{
    const typeinfo_t *x = layout (t);

    if (from != to)
        e.b.CreateMemCpy (to, alignof_ (e, t, to), from, alignof_ (e, t, from),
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

/* Return N as a `usize`.  */
ConstantInt *
wordof (emitter_t &e, uint64_t n)
{
    return ConstantInt::get (e.word, n);
}

/* Return the address N bytes behind AT.  */
Value *
offset (emitter_t &e, Value *at, uint64_t n)
{
    return n ? e.b.CreateGEP (e.b.getInt8Ty (), at, e.b.getInt64 (n), "",
                              GEPNoWrapFlags::inBounds ()
                                  | GEPNoWrapFlags::noUnsignedWrap ())
             : at;
}
