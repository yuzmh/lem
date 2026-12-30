/* decl.cc - Declares functions, with all that is known about them.

   Part of the LEM project, under the MIT License.
   SPDX-License-Identifier: MIT.  */

#include "emit/emit.h"

/* Functions.  */

/* Return whether a T has a raw pointer in it.  */
static bool
haspointer (type_t t)
{
    const typeinfo_t *x = layout (t);

    if (x->kind == t_ptr)
        return true;

    if (x->kind == t_array || x->kind == t_refine || x->kind == t_range)
        return haspointer (x->of);

    each (f, x->fields) if (haspointer (f)) return true;

    return false;
}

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

    each (t, x->params)
    {
        Type *p = passed (e, t);

        if (isfat (t))
        {
            params.push_back (e.b.getPtrTy ());
            params.push_back (e.b.getInt64Ty ());
        }
        else if (p || layout (t)->size)
            params.push_back (p ? p : e.b.getPtrTy ());
    }

    auto *type
        = FunctionType::get (result ? result : e.b.getVoidTy (), params, false);
    auto *f = Function::Create (type, Function::ExternalLinkage, name, e.m);

    list_t attrs = x->decl ? decls.at[x->decl].attrs : 0;

    f->setDoesNotThrow ();
    f->addFnAttr ("probe-stack", "inline-asm");
    f->setUnnamedAddr (GlobalValue::UnnamedAddr::Global);

    if (!isown)
    {
        /* Only code of LEM calls it, so it need not do as C does.  What is cold
           leaves the registers of its caller alone.  */
        f->setVisibility (GlobalValue::HiddenVisibility);
        f->setCallingConv (attrof (attrs, "cold") && !ismemory
                                   && x->result != ty_never
                               ? CallingConv::PreserveMost
                               : CallingConv::Fast);
    }

    if (x->result == ty_never)
        f->setDoesNotReturn ();

    if (attrof (attrs, "cold"))
        f->addFnAttr (Attribute::Cold);

    if (attrof (attrs, "noinline"))
        f->addFnAttr (Attribute::NoInline);
    else if (x->isinline)
        f->addFnAttr (Attribute::InlineHint);

    /* What own.c, loan.c and eff.c have made sure of.  */
    if (!x->isextern)
    {
        bool isclosed = !(x->effects & (ef_alloc | ef_other));
        bool hasmemory = false;

        each (t, x->params) hasmemory
            |= layout (t)->hasref || haspointer (t) || !passed (e, t);

        if (isclosed)
        {
            f->addFnAttr (Attribute::NoFree);
            f->addFnAttr (Attribute::NoSync);
            f->addFnAttr (Attribute::NoCallback);
        }

        if (!x->effects)
            f->setMemoryEffects (ismemory    ? MemoryEffects::argMemOnly ()
                                                   | MemoryEffects::readOnly ()
                                 : hasmemory ? MemoryEffects::readOnly ()
                                             : MemoryEffects::none ());
    }

    auto isfact = [&] (unsigned at, type_t t, bool isshared)
    {
        /* A reference of a parameter is the only way to what it points to, or
           nobody changes that.  */
        const typeinfo_t *to = layout (types.at[baseof (t)].of);

        f->addParamAttr (at, Attribute::NoAlias);
        f->addParamAttr (at, Attribute::NonNull);
        f->addParamAttr (at,
                         Attribute::getWithAlignment (e.c, Align (to->align)));

        if (to->size && !isfat (t))
            f->addDereferenceableParamAttr (at, to->size);

        if (isshared)
            f->addParamAttr (at, Attribute::ReadOnly);
    };

    auto isbytes = [&] (unsigned at, type_t t)
    {
        f->addParamAttr (at, Attribute::NoAlias);
        f->addParamAttr (at, Attribute::NoUndef);
        f->addParamAttr (at, Attribute::NonNull);
        f->addParamAttr (
            at, Attribute::getWithAlignment (e.c, Align (layout (t)->align)));
        f->addDereferenceableParamAttr (at, layout (t)->size);
    };

    unsigned at = 0;

    if (ismemory)
    {
        isbytes (at, x->result);
        f->addParamAttr (at++, Attribute::Writable);
    }
    else if (result && isscalar (x->result) && !x->isextern)
    {
        type_t t = x->result;
        const typeinfo_t *y = types.at + baseof (t);

        f->addRetAttr (Attribute::NoUndef);

        if (auto range = rangeof (t))
            f->addRangeRetAttr (*range);

        if (y->kind == t_ref && !isfat (t))
        {
            const typeinfo_t *to = layout (y->of);

            f->addRetAttr (Attribute::NonNull);
            f->addRetAttr (
                Attribute::getWithAlignment (e.c, Align (to->align)));

            if (to->size)
                f->addRetAttr (
                    Attribute::getWithDereferenceableBytes (e.c, to->size));
        }
    }

    each (t, x->params)
    {
        const typeinfo_t *y = types.at + baseof (t);

        if (!layout (t)->size)
            continue;

        if (!passed (e, t))
            isbytes (at, t);
        else if (isscalar (t))
        {
            f->addParamAttr (at, Attribute::NoUndef);

            if (y->kind == t_ref)
                isfact (at, t, !y->ismut);

            if (auto range = rangeof (t))
                f->addParamAttr (
                    at, Attribute::get (e.c, Attribute::Range, *range));

            if (x->isextern && (y->kind == t_int || y->kind == t_bool)
                && y->bits < 32)
                f->addParamAttr (at, y->issigned ? Attribute::SExt
                                                 : Attribute::ZExt);

            if (isfat (t))
            {
                f->addParamAttr (++at, Attribute::NoUndef);

                if (y->kind == t_ref)
                    f->addParamAttr (at, Attribute::get (e.c, Attribute::Range,
                                                         lengths (t)));
            }
        }

        at++;
    }

    return f;
}
