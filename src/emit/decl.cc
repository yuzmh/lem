/* decl.cc - Declares functions, with all that is known about them.

   Part of the LEM project, under the MIT License.
   SPDX-License-Identifier: MIT.  */

#include "emit/emit.h"
#include <elf.h>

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

    each (f, x->fields)
        if (haspointer (f))
            return true;

    return false;
}

FunctionType *
shapeof (emitter_t &e, list_t list, uint32_t n, type_t of, bool isobject,
         bool isopen)
{
    SmallVector<Type *> params;
    Type *result = passed (e, of);

    if (!result && layout (of)->size)
        params.push_back (e.b.getPtrTy ());

    for (uint32_t i = 0; i < n; i++)
    {
        type_t t = itemof (list, i);
        Type *p = passed (e, t);

        if (isfat (t))
        {
            params.push_back (e.b.getPtrTy ());

            if (i || !isobject)
                params.push_back (e.word);
        }
        else if (p || layout (t)->size)
            params.push_back (p ? p : e.b.getPtrTy ());
    }

    return FunctionType::get (result ? result : e.b.getVoidTy (), params,
                              isopen);
}

/* Return how a T is made 32 bits wide in a call as in C, if it is.  */
static Attribute::AttrKind
extension (type_t t)
{
    const typeinfo_t *x = types.at + baseof (t);

    return (x->kind != t_int && x->kind != t_bool)
                   || (x->kind == t_int && x->bits >= 32)
               ? Attribute::None
           : x->issigned ? Attribute::SExt
                         : Attribute::ZExt;
}

AttributeList
extended (emitter_t &e, list_t list, uint32_t n, type_t of, bool isobject)
{
    AttributeList all;
    unsigned at = !passed (e, of) && layout (of)->size;

    if (auto kind = extension (of))
        all = all.addRetAttribute (e.c, kind);

    for (uint32_t i = 0; i < n; i++)
    {
        type_t t = itemof (list, i);

        if (!layout (t)->size)
            continue;

        if (auto kind = extension (t))
            all = all.addParamAttribute (e.c, at, kind);

        at += 1 + (isfat (t) && (i || !isobject));
    }

    return all;
}

/* Return the name of the instructions that TEXT names, as LLVM has it.  */
static std::string
featureof (const char *text)
{
    std::string name = text;

    /* A name has no dots.  */
    if (name.rfind ("sse4_", 0) == 0)
        name[4] = '.';

    return name;
}

/* Return the function I, which is declared if it is new.  */
Function *
declare (emitter_t &e, inst_t i)
{
    const instinfo_t *x = insts.at + i;
    bool isown = x->isnamed;
    const char *name = x->symbol ? x->symbol
                       : isown   ? x->name
                                 : mangled (0, x->name);

    if (Function *known = e.m.getFunction (name))
        return known;

    Type *result = passed (e, x->result);
    bool ismemory = !result && layout (x->result)->size;
    FunctionType *type = shapeof (e, x->params, countof (x->params), x->result,
                                  false, isvarying (i));
    auto *f = Function::Create (type, Function::ExternalLinkage, name, e.m);

    list_t attrs = x->decl ? decls.at[x->decl].attrs : 0;

    f->setDoesNotThrow ();

    /* A large frame touches each of its pages, so that none is jumped over.
       Where nothing watches the stack, there is nothing to touch.  */
    if (target.isunix)
        f->addFnAttr ("probe-stack", "inline-asm");

    f->setUnnamedAddr (GlobalValue::UnnamedAddr::Global);

    if (!isown)
    {
        /* Only code of LEM calls it, so it need not do as C does.  What is cold
           leaves the registers of its caller alone.  Who has the address of a
           function calls it as in C.  */
        f->setVisibility (GlobalValue::HiddenVisibility);
        f->setCallingConv (
            x->istaken ? CallingConv::C
            : attrof (attrs, "cold") && !ismemory && x->result != ty_never
                    && target.format != f_wasm && target.word == 8
                    && (target.isx86 || target.object == EM_AARCH64)
                ? CallingConv::PreserveMost
                : CallingConv::Fast);
    }

    if (x->result == ty_never)
        f->setDoesNotReturn ();

    if (attrof (attrs, "cold"))
        f->addFnAttr (Attribute::Cold);

    if (attrof (attrs, "hot"))
        f->addFnAttr (Attribute::Hot);

    if (const char *section = attrtext (attrs, "section"))
        f->setSection (section);

    if (node_t own = attrof (attrs, "target"))
    {
        std::string all;

        for (uint32_t i = 0; const char *text = attrarg (own, i); i++)
            all += (i ? ",+" : "+") + featureof (text);

        f->addFnAttr ("target-features", all);
    }

    if (attrof (attrs, "noinline"))
        f->addFnAttr (Attribute::NoInline);
    else if (x->isinline)
        f->addFnAttr (Attribute::InlineHint);

    /* What own.c, loan.c and eff.c have made sure of.  */
    if (!x->isextern)
    {
        bool isclosed = !(x->effects & (ef_alloc | ef_other));
        bool hasmemory = false;

        each (t, x->params)
            hasmemory |= layout (t)->hasref || haspointer (t) || !passed (e, t);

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

        /* An atomic changes behind any reference.  */
        bool isfree = isshared && to->hasatomic;

        if (!isfree)
            f->addParamAttr (at, Attribute::NoAlias);

        f->addParamAttr (at, Attribute::NonNull);
        f->addParamAttr (at,
                         Attribute::getWithAlignment (e.c, Align (to->align)));

        if (to->size && !isfat (t))
            f->addDereferenceableParamAttr (at, to->size);

        if (isshared && !isfree)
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

    bool isc = isown || x->istaken;

    if (auto kind = isc ? extension (x->result) : Attribute::None)
        f->addRetAttr (kind);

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

            if (auto kind = isc ? extension (t) : Attribute::None)
                f->addParamAttr (at, kind);

            if (isfat (t))
            {
                f->addParamAttr (++at, Attribute::NoUndef);

                if (y->kind == t_ref && types.at[y->of].kind != t_dyn)
                    f->addParamAttr (at, Attribute::get (e.c, Attribute::Range,
                                                         lengths (t)));
            }
        }

        at++;
    }

    return f;
}
