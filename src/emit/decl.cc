/* decl.cc - Declares functions, with all that is known about them.

   Part of the LEM project, under the MIT License.
   SPDX-License-Identifier: MIT.  */

#include "emit/emit.h"
#include <elf.h>

/* Functions.  */

FunctionType *
shapeof (emitter_t &e, list_t list, uint32_t n, type_t of, bool isobject,
         bool isopen)
{
    SmallVector<Type *> params;
    Type *result = resultof (e, of);

    if (!result && layout (of)->size)
        params.push_back (e.b.getPtrTy ());

    for (uint32_t i = 0; i < n; i++)
    {
        type_t t = itemof (list, i);

        /* The function of an object knows its type.  */
        if (isfat (t) && !i && isobject)
        {
            params.push_back (e.b.getPtrTy ());
            continue;
        }

        parts_t all = partsof_ (e, t);

        for (const part_t &x : all)
            params.push_back (x.type);

        if (all.empty () && layout (t)->size)
            params.push_back (e.b.getPtrTy ());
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

/* Add to ALL what is known of each scalar T.  */
static void
addscalar (AttrBuilder &all, type_t t)
{
    const typeinfo_t *x = types.at + baseof (t);

    all.addAttribute (Attribute::NoUndef);

    if (auto range = rangeof (t))
        all.addRangeAttr (*range);

    if (x->kind != t_ref)
        return;

    const typeinfo_t *to = layout (x->of);

    all.addAttribute (Attribute::NonNull);
    all.addAlignmentAttr (Align (to->align));

    if (to->size && !isfat (t))
        all.addDereferenceableAttr (to->size);
}

/* Add to ALL what is known of the reference T, which a function gets.  It is
   the only way to what it points to, or nobody changes that.  */
static void
addreference (AttrBuilder &all, type_t t)
{
    const typeinfo_t *x = types.at + baseof (t), *to = layout (x->of);

    /* An atomic changes behind any reference.  */
    if (!x->ismut && to->hasatomic)
        return;

    all.addAttribute (Attribute::NoAlias);

    if (!x->ismut)
        all.addAttribute (Attribute::ReadOnly);
    else if (to->size && !isfat (t))
        all.addAttribute (Attribute::Writable);
}

/* Add to ALL what is known of the address of a T that a function gets as its
   own.  */
static void
addaddress (AttrBuilder &all, type_t t)
{
    all.addAttribute (Attribute::NoAlias);
    all.addAttribute (Attribute::NoUndef);
    all.addAttribute (Attribute::NonNull);
    all.addAlignmentAttr (Align (layout (t)->align));
    all.addDereferenceableAttr (layout (t)->size);
}

AttributeList
factsof (emitter_t &e, list_t list, uint32_t n, type_t of, bool isobject,
         bool isc, bool isextern)
{
    SmallVector<AttributeSet> params;
    AttrBuilder result (e.c);

    /* Without passes, only what changes how a function is called counts.  */
    if (options.level <= l_dev && !isc)
        return {};

    auto add = [&] (const AttrBuilder &x)
    {
        params.push_back (AttributeSet::get (e.c, x));
    };

    if (!resultof (e, of) && layout (of)->size)
    {
        AttrBuilder x (e.c);

        addaddress (x, of);
        x.addAttribute (Attribute::Writable);
        add (x);
    }
    else if (isscalar (of) && !isextern && !isfat (of))
        addscalar (result, of);

    if (auto kind = isc ? extension (of) : Attribute::None)
        result.addAttribute (kind);

    for (uint32_t i = 0; i < n; i++)
    {
        type_t t = itemof (list, i);
        parts_t all = partsof_ (e, t);
        bool isown = isfat (t) && !i && isobject;

        if (all.empty () && layout (t)->size)
        {
            AttrBuilder x (e.c);

            /* Only the function itself has it, up to its end.  */
            addaddress (x, t);
            x.addDeadOnReturnAttr (DeadOnReturnInfo (layout (t)->size));
            add (x);
        }

        for (size_t k = 0; k < (isown ? 1 : all.size ()); k++)
        {
            const part_t &p = all[k];
            AttrBuilder x (e.c);

            if (p.of)
                addscalar (x, p.of);

            if (p.of && types.at[baseof (p.of)].kind == t_ref)
                addreference (x, p.of);

            /* The length behind an address.  */
            if (k && all[k - 1].of && isfat (all[k - 1].of))
            {
                type_t ref = baseof (all[k - 1].of);

                x.addAttribute (Attribute::NoUndef);

                if (types.at[ref].kind == t_ref && !p.type->isPointerTy ())
                    x.addRangeAttr (lengths (ref));
            }

            if (auto kind
                = isc && isscalar (t) ? extension (t) : Attribute::None)
                x.addAttribute (kind);

            add (x);
        }
    }

    return AttributeList::get (e.c, AttributeSet (),
                               AttributeSet::get (e.c, result), params);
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

    bool ismemory = !resultof (e, x->result) && layout (x->result)->size;
    FunctionType *type = shapeof (e, x->params, countof (x->params), x->result,
                                  false, isvarying (i));
    auto *f = Function::Create (type, Function::ExternalLinkage, name, e.m);

    list_t attrs = x->decl ? decls.at[x->decl].attrs : 0;

    f->setAttributes (factsof (e, x->params, countof (x->params), x->result,
                               false, isown || x->istaken, x->isextern));
    f->setDoesNotThrow ();

    /* A large frame touches each of its pages, so that none is jumped over.
       Where nothing watches the stack, there is nothing to touch.  */
    if (target.isunix)
        f->addFnAttr ("probe-stack", "inline-asm");

    /* Nobody compares addresses, unless a setting says so.  */
    if (!x->istaken || !machine.icf || says (machine.icf, "all"))
        f->setUnnamedAddr (GlobalValue::UnnamedAddr::Global);

    if (!isown)
    {
        /* Only code of LEM calls it, so it need not do as C does.  What is cold
           leaves the registers of its caller alone.  Who has the address of a
           function calls it as in C.  */
        f->setVisibility (GlobalValue::HiddenVisibility);
        f->setCallingConv (
            x->istaken || options.level <= l_dev ? CallingConv::C
            : attrof (attrs, name_cold) && !ismemory && x->result != ty_never
                    && target.format != f_wasm && target.word == 8
                    && (target.isx86 || target.object == EM_AARCH64)
                ? CallingConv::PreserveMost
                : CallingConv::Fast);
    }

    if (x->result == ty_never)
        f->setDoesNotReturn ();

    if (attrof (attrs, name_cold))
        f->addFnAttr (Attribute::Cold);

    if (attrof (attrs, name_hot))
        f->addFnAttr (Attribute::Hot);

    if (const char *section = attrtext (attrs, name_section))
        f->setSection (section);

    if (node_t own = attrof (attrs, name_target))
    {
        std::string all;

        for (uint32_t i = 0; const char *text = attrarg (own, i); i++)
            all += (i ? ",+" : "+") + featureof (text);

        f->addFnAttr ("target-features", all);
    }

    static const Attribute::AttrKind inlining[]
        = { Attribute::None, Attribute::InlineHint, Attribute::AlwaysInline,
            Attribute::NoInline };

    if (x->inlining)
        f->addFnAttr (inlining[x->inlining]);

    /* What own.c, loan.c and eff.c have made sure of.  */
    if (!x->isextern && options.level > l_dev)
    {
        bool isclosed = !(x->effects & (ef_alloc | ef_other));
        bool isreading = x->effects & ef_read;

        each (t, x->params)
            isreading |= partsof_ (e, t).empty () && layout (t)->size;

        if (isclosed)
        {
            f->addFnAttr (Attribute::NoFree);
            f->addFnAttr (Attribute::NoSync);
            f->addFnAttr (Attribute::NoCallback);
        }

        if (!(x->effects & ~ef_read))
        {
            f->setMemoryEffects (ismemory    ? MemoryEffects::argMemOnly ()
                                                   | MemoryEffects::readOnly ()
                                 : isreading ? MemoryEffects::readOnly ()
                                             : MemoryEffects::none ());

            /* Such a function has no use for a reference that can write.  */
            for (unsigned k = ismemory; k < f->arg_size (); k++)
                f->removeParamAttr (k, Attribute::Writable);
        }
    }

    return f;
}
