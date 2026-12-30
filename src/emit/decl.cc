/* decl.cc - Declares functions, with all that is known about them.

   Part of the LEM project, under the MIT License.
   SPDX-License-Identifier: MIT.  */

#include "emit/emit.h"

/* Functions.  */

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

    each (t, x->params) if (Type *p = passed (e, t)) params.push_back (p);
    else if (layout (t)->size) params.push_back (e.b.getPtrTy ());

    auto *type
        = FunctionType::get (result ? result : e.b.getVoidTy (), params, false);
    auto *f = Function::Create (type, Function::ExternalLinkage, name, e.m);

    f->setDoesNotThrow ();
    f->addFnAttr ("probe-stack", "inline-asm");

    if (!isown)
        f->setVisibility (GlobalValue::HiddenVisibility);

    if (x->result == ty_never)
        f->setDoesNotReturn ();

    if (x->decl && attrof (decls.at[x->decl].attrs, "cold"))
        f->addFnAttr (Attribute::Cold);

    if (x->isinline)
        f->addFnAttr (Attribute::InlineHint);

    /* It changes nothing that others can see.  */
    if (!x->isextern && !x->effects && !ismemory
        && llvm::all_of (params, [] (Type *t) { return !t->isPointerTy (); }))
        f->setOnlyReadsMemory ();

    unsigned at = 0;

    if (ismemory)
    {
        f->addParamAttr (at, Attribute::NoAlias);
        f->addParamAttr (at, Attribute::getWithAlignment (
                                 e.c, Align (layout (x->result)->align)));
        at++;
    }

    each (t, x->params)
    {
        const typeinfo_t *y = types.at + baseof (t);

        if (!layout (t)->size)
            continue;

        if (!passed (e, t))
        {
            f->addParamAttr (at, Attribute::NoAlias);
            f->addParamAttr (at, Attribute::getWithAlignment (
                                     e.c, Align (layout (t)->align)));
        }
        else if (y->kind == t_ref && !isfat (t))
        {
            /* own.c has made sure of all this.  */
            const typeinfo_t *to = layout (y->of);

            f->addParamAttr (at, Attribute::NoAlias);
            f->addParamAttr (at, Attribute::NonNull);
            f->addParamAttr (
                at, Attribute::getWithAlignment (e.c, Align (to->align)));

            if (to->size)
                f->addDereferenceableParamAttr (at, to->size);

            if (!y->ismut)
                f->addParamAttr (at, Attribute::ReadOnly);
        }
        else if (x->isextern && (y->kind == t_int || y->kind == t_bool)
                 && y->bits < 32)
            f->addParamAttr (at,
                             y->issigned ? Attribute::SExt : Attribute::ZExt);

        at++;
    }

    return f;
}
