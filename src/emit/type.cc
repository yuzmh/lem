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
