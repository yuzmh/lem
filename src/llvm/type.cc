/* type.cc - Types and memory.

   Part of the Melo project, under the MIT License.
   SPDX-License-Identifier: MIT.  */

#include "llvm/emit.h"

/* Types.  */

Type *
second (emitter_t &e, type_t t)
{
    type_t of = types.at[baseof (t)].of;

    return types.at[of].kind == t_dyn ? static_cast<Type *> (e.b.getPtrTy ())
                                      : e.word;
}

Type *
typeof_ (emitter_t &e, type_t t)
{
    t = baseof (t);

    if (isfat (t))
        return StructType::get (e.b.getPtrTy (), second (e, t));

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

/* Add the scalars in a T at AT to ALL, and return false if there are too many.
   With ISSURE, each such value has them.  */
static bool
collect (emitter_t &e, type_t t, uint64_t at, bool issure, parts_t &all)
{
    const typeinfo_t *x = layout (t);

    if (!x->size)
        return true;

    if (all.size () > 16)
        return false;

    if (isfat (t))
    {
        all.push_back ({ at, e.b.getPtrTy (), issure ? t : 0 });
        all.push_back ({ at + target.word, second (e, t), 0 });

        return true;
    }

    if (isscalar (t))
    {
        type_t of = baseof (t) == ty_bool ? (type_t)ty_u8 : t;

        all.push_back ({ at, typeof_ (e, of), issure ? t : 0 });

        return true;
    }

    if (x->kind == t_refine)
        return collect (e, x->of, at, issure, all);

    if (x->kind == t_array)
    {
        uint64_t size = layout (x->of)->size;

        for (uint64_t i = 0; i < x->value; i++)
            if (!collect (e, x->of, at + i * size, issure, all))
                return false;

        return true;
    }

    /* An enum has one of its variants, and a generator some of its fields.  */
    bool isenum = x->kind == t_enum;

    if (isenum && !x->niche)
        all.push_back (
            { at + x->tagat, typeof_ (e, tagof (t)), issure ? tagof (t) : 0 });

    each (f, x->fields)
        if (!collect (e, f, at + itemof (x->places, i_f),
                      issure && !isenum && x->kind != t_gen, all))
            return false;

    return true;
}

/* Return how many bytes the scalar X has.  */
static uint64_t
sizeofpart (const part_t &x)
{
    return x.type->isPointerTy () ? target.word
                                  : (x.type->getScalarSizeInBits () + 7) / 8;
}

/* Make one number of all in ALL, the sorted parts of a T, that begin in the
   same word as part I.  Return false if one of them goes on in the next.  */
static bool
combine (emitter_t &e, type_t t, parts_t &all, size_t i)
{
    uint64_t word = target.word, at = all[i].at / word * word;
    uint64_t size = layout (t)->size - at;
    size_t end = i;

    while (i && all[i - 1].at >= at)
        i--;

    while (end < all.size () && all[end].at < at + word)
        end++;

    for (size_t k = i; k < end; k++)
        if (all[k].at + sizeofpart (all[k]) > at + word)
            return false;

    size = size < word ? size : word;

    /* What an address is made from must not get lost in a number.  */
    all[i] = { at,
               size == word && haspointerat (t, at)
                   ? static_cast<Type *> (e.b.getPtrTy ())
                   : e.b.getIntNTy (size * 8),
               0 };
    all.erase (all.begin () + i + 1, all.begin () + end);

    return true;
}

/* Return a vector if a T is an array of numbers with the size of one, or a
   struct with nothing but that, or else null.  A longer one is in memory, as
   its registers depend on what the function may use.  */
static Type *
vectorin (emitter_t &e, type_t t)
{
    while (layout (t)->kind == t_struct && countof (types.at[t].fields) == 1)
        t = itemof (types.at[t].fields, 0);

    type_t of;
    uint32_t n = lanesof (t, &of);

    return n < 2 || layout (t)->size != 16
               ? nullptr
               : FixedVectorType::get (
                     of == ty_bool ? e.b.getInt8Ty () : typeof_ (e, of), n);
}

/* Return whether so many registers are there for ALL.  */
static bool
isfitting (const parts_t &all, bool isresult)
{
    uint64_t words = 0, floats = 0;

    for (const part_t &x : all)
        if (x.type->isFloatingPointTy ())
            floats++;
        else
            words += (sizeofpart (x) + target.word - 1) / target.word;

    return words <= (isresult ? target.results : 3u) && words + floats <= 4;
}

parts_t
partsof_ (emitter_t &e, type_t t, bool isresult)
{
    uint64_t word = target.word, size = layout (t)->size;
    parts_t all;

    if (isscalar (t))
        return isfat (t) ? parts_t{ { 0, e.b.getPtrTy (), t },
                                    { word, second (e, t), 0 } }
                         : parts_t{ { 0, typeof_ (e, t), t } };

    if (Type *v = size == 16 ? vectorin (e, t) : nullptr)
        return { { 0, v, 0 } };

    if (!size || size > 4 * 16 || !collect (e, t, 0, true, all))
        return {};

    /* Parts of several variants can be in one place.  */
    stable_sort (all,
                 [] (const part_t &a, const part_t &b) { return a.at < b.at; });

    for (size_t i = 1; i < all.size (); i++)
    {
        part_t &a = all[i - 1], &b = all[i];
        uint64_t end = a.at + sizeofpart (a);

        if (b.at >= end)
            continue;

        if (a.at == b.at && a.type == b.type)
            all.erase (all.begin () + i--);
        else if (a.at / word != b.at / word || !combine (e, t, all, i))
            return {};
        else
            i = 0;
    }

    if (isfitting (all, isresult))
        return all;

    /* Small numbers share a register if there are not enough.  */
    for (size_t i = 0; i < all.size (); i++)
        if (sizeofpart (all[i]) < word && !combine (e, t, all, i))
            return {};

    return isfitting (all, isresult) ? all : parts_t ();
}

Type *
resultof (emitter_t &e, type_t t)
{
    if (isscalar (t))
        return typeof_ (e, t);

    parts_t all = partsof_ (e, t, true);
    SmallVector<Type *> list;

    for (const part_t &x : all)
        list.push_back (x.type);

    return list.empty ()       ? nullptr
           : list.size () == 1 ? list[0]
                               : StructType::get (e.c, list);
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

    return size ? mostmemory / size : mostsize;
}

ConstantRange
lengths (type_t t)
{
    unsigned bits = target.word * 8;

    return ConstantRange (APInt (bits, 0), APInt (bits, mostlength (t) + 1));
}

void
alwaysset (LoadInst *v)
{
    v->setMetadata (LLVMContext::MD_noundef,
                    MDNode::get (v->getContext (), {}));
}

void
within (LoadInst *v, const ConstantRange &range)
{
    v->setMetadata (LLVMContext::MD_range,
                    MDBuilder (v->getContext ())
                        .createRange (range.getLower (), range.getUpper ()));
}

/* Tell LLVM what V, a scalar T that was loaded, is.  A raw pointer to it may
   have been made from anything, so only references have more to tell.  */
static LoadInst *
known (emitter_t &e, type_t t, LoadInst *v)
{
    const typeinfo_t *x = types.at + baseof (t);

    /* Only passes ask for this.  */
    if (options.level <= l_dev)
        return v;

    alwaysset (v);

    if (auto range = rangeof (t))
        within (v, *range);

    if (x->kind == t_ref)
    {
        const typeinfo_t *to = layout (x->of);
        auto number = [&] (uint64_t n)
        {
            return MDNode::get (e.c,
                                ConstantAsMetadata::get (e.b.getInt64 (n)));
        };

        v->setMetadata (LLVMContext::MD_nonnull, MDNode::get (e.c, {}));

        if (to->align > 1)
            v->setMetadata (LLVMContext::MD_align, number (to->align));

        if (to->size && !isfat (t))
            v->setMetadata (LLVMContext::MD_dereferenceable, number (to->size));
    }

    return v;
}

Align
alignof_ (emitter_t &e, type_t t, Value *at)
{
    return Align (e.loose.empty () || !e.loose.count (at) ? layout (t)->align
                                                          : 1);
}

/* Return a T that lies at AT.  */
Value *
loadfrom (emitter_t &e, type_t t, Value *at, bool isexact)
{
    Align align = alignof_ (e, t, at);

    if (baseof (t) == ty_bool)
    {
        LoadInst *v = known (
            e, ty_u8,
            e.b.CreateAlignedLoad (e.b.getInt8Ty (), at, align, isexact));

        within (v, ConstantRange (APInt (8, 0), APInt (8, 2)));

        return e.b.CreateTrunc (v, e.b.getInt1Ty (), "", true);
    }

    if (isfat (t))
    {
        /* Two loads tell more than one of both.  */
        LoadInst *v
            = known (e, t, e.b.CreateAlignedLoad (e.b.getPtrTy (), at, align));
        LoadInst *n
            = known (e, ty_usize,
                     e.b.CreateAlignedLoad (
                         second (e, t), offset (e, at, target.word), align));

        if (types.at[baseof (t)].kind == t_ref
            && types.at[types.at[baseof (t)].of].kind != t_dyn)
            within (n, lengths (t));

        return both (e, v, n);
    }

    return known (e, t,
                  e.b.CreateAlignedLoad (typeof_ (e, t), at, align, isexact));
}

Value *
both (emitter_t &e, Value *at, Value *n)
{
    Value *v
        = PoisonValue::get (StructType::get (at->getType (), n->getType ()));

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
storeto (emitter_t &e, type_t t, Value *v, Value *at, bool isexact)
{
    Align align = alignof_ (e, t, at);

    if (isfat (t))
    {
        e.b.CreateAlignedStore (half (e, v, 0), at, align);
        e.b.CreateAlignedStore (half (e, v, 1), offset (e, at, target.word),
                                align);

        return;
    }

    if (baseof (t) == ty_bool)
        v = e.b.CreateZExt (v, e.b.getInt8Ty ());

    e.b.CreateAlignedStore (v, at, align, isexact);
}

Value *
loadpart (emitter_t &e, type_t t, const part_t &p, Value *at)
{
    LoadInst *v
        = e.b.CreateAlignedLoad (p.type, offset (e, at, p.at),
                                 commonAlignment (alignof_ (e, t, at), p.at));

    return p.of ? known (e, baseof (p.of) == ty_bool ? (type_t)ty_u8 : p.of, v)
                : v;
}

void
storepart (emitter_t &e, type_t t, const part_t &p, Value *v, Value *at)
{
    e.b.CreateAlignedStore (v, offset (e, at, p.at),
                            commonAlignment (alignof_ (e, t, at), p.at));
}

Value *
gather (emitter_t &e, type_t t, Value *at)
{
    parts_t all = partsof_ (e, t, true);

    if (all.size () == 1)
        return loadpart (e, t, all[0], at);

    Value *v = PoisonValue::get (resultof (e, t));

    for (size_t i = 0; i < all.size (); i++)
        v = e.b.CreateInsertValue (v, loadpart (e, t, all[i], at), i);

    return v;
}

void
scatter (emitter_t &e, type_t t, Value *v, Value *at)
{
    parts_t all = partsof_ (e, t, true);

    for (size_t i = 0; i < all.size (); i++)
        storepart (e, t, all[i],
                   all.size () == 1 ? v : e.b.CreateExtractValue (v, i), at);
}

/* Return whether V is zero, or the address of a constant that is.  */
bool
iszero (Value *v)
{
    if (auto *g = dyn_cast<GlobalVariable> (v))
        return g->hasPrivateLinkage () && g->getInitializer ()->isNullValue ();

    auto *c = dyn_cast<Constant> (v);

    return c && c->isNullValue ();
}

/* Copy a T from FROM to TO.  */
void
copy (emitter_t &e, type_t t, Value *from, Value *to)
{
    uint64_t size = layout (t)->size;

    if (from == to)
        return;

    if (!iszero (from))
    {
        e.b.CreateMemCpy (to, alignof_ (e, t, to), from, alignof_ (e, t, from),
                          size);

        return;
    }

    /* Zeros need no copy in the program.  */
    e.b.CreateMemSet (to, e.b.getInt8 (0), size, alignof_ (e, t, to));

    if (from->use_empty ())
        cast<GlobalVariable> (from)->eraseFromParent ();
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

Value *
offset (emitter_t &e, Value *at, uint64_t n)
{
    return n ? element (e, 1, at, e.b.getInt64 (n)) : at;
}

Value *
element (emitter_t &e, uint64_t size, Value *at, Value *i)
{
    Type *byte = e.b.getInt8Ty ();

    return e.b.CreateGEP (
        size == 1 ? byte : ArrayType::get (byte, size), at, i, "",
        GEPNoWrapFlags::inBounds () | GEPNoWrapFlags::noUnsignedWrap ());
}

Value *
sameelement (emitter_t &e, uint64_t size, Value *at, Value *i)
{
    for (auto &x : e.elements)
        if (x.at == at && x.i == i && x.size == size
            && cast<Instruction> (x.is)->getParent () == e.b.GetInsertBlock ())
            return x.is;

    Value *is = element (e, size, at, i);

    /* What is made of constants only is no instruction.  */
    if (isa<Instruction> (is))
        e.elements[e.nelements++ % std::size (e.elements)]
            = { at, i, is, size };

    return is;
}

CallInst *
callto (emitter_t &e, const char *name, Type *of, ArrayRef<Value *> args)
{
    SmallVector<Type *> types;

    for (Value *x : args)
        types.push_back (x->getType ());

    return e.b.CreateCall (
        e.m.getOrInsertFunction (name, FunctionType::get (of, types, false)),
        args);
}
