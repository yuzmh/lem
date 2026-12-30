/* value.cc - Constants, places and operands.

   Part of the LEM project, under the MIT License.
   SPDX-License-Identifier: MIT.  */

#include "emit/emit.h"

/* Constants.  */

/* Return the address of these bytes.  */
Constant *
bytes (emitter_t &e, StringRef text, uint32_t align)
{
    auto *data = ConstantDataArray::getString (e.c, text, false);
    auto *g = new GlobalVariable (e.m, data->getType (), true,
                                  GlobalValue::PrivateLinkage, data);

    g->setUnnamedAddr (GlobalValue::UnnamedAddr::Global);
    g->setAlignment (Align (align));

    return g;
}

/* Return the address of the static D.  */
static Constant *
staticof (emitter_t &e, decl_t d)
{
    std::string name = std::string ("lem.static.") + declpath (d);
    const blob_t *x = blobs.at + decls.at[d].blob;

    if (GlobalVariable *known = e.m.getGlobalVariable (name))
        return known;

    type_t t = baseof (decls.at[d].type);
    Constant *data;

    if (types.at[t].kind == t_ref)
    {
        struct
        {
            const char *at;
            uint64_t n;
        } text;

        memcpy (&text, x->at, sizeof text);
        data = ConstantStruct::getAnon (
            { bytes (e, StringRef (text.at, text.n), 1),
              e.b.getInt64 (text.n) });
    }
    else
        data = ConstantDataArray::getString (
            e.c, StringRef ((const char *)x->at, x->size), false);

    /* Each unit has a copy, and the linker keeps one.  */
    auto *g = new GlobalVariable (e.m, data->getType (), true,
                                  GlobalValue::LinkOnceODRLinkage, data, name);

    g->setVisibility (GlobalValue::HiddenVisibility);
    g->setAlignment (Align (std::max (x->align, 1u)));

    return g;
}

/* Return the constant number I.  Large ones are an address.  */
static Value *
constant (emitter_t &e, uint32_t i)
{
    const constant_t *x = e.mir->constants.at + i;
    type_t t = baseof (x->type);

    switch (x->kind)
    {
    case c_text:
        return ConstantStruct::getAnon (
            { bytes (e, StringRef (textof (x->a), lenof (x->a)), 1),
              e.b.getInt64 (lenof (x->a)) });

    case c_blob:
        return bytes (
            e, StringRef ((const char *)blobs.at[x->a].at, blobs.at[x->a].size),
            blobs.at[x->a].align);

    case c_static:
        return staticof (e, x->a);
    }

    Type *type = typeof_ (e, t);

    if (types.at[t].kind == t_bool)
        return e.b.getInt1 (x->bits & 1);

    uint64_t words[] = { (uint64_t)x->bits, (uint64_t)(x->bits >> 64) };
    APInt bits (types.at[t].bits, ArrayRef<uint64_t> (words));

    if (type->isFloatingPointTy ())
        return ConstantFP::get (e.c, APFloat (type->getFltSemantics (), bits));

    return ConstantInt::get (e.c, bits);
}

/* Places and operands.  */

/* Return the address of PLACE without its last LESS steps.  */
Value *
address (emitter_t &e, uint32_t place, uint32_t less)
{
    const mir_t *m = e.mir;
    const place_t *p = m->places.at + place;
    type_t t = m->locals.at[p->local].type;
    Value *at = e.locals[p->local];
    bool isvalue = m->locals.at[p->local].isvalue;

    for (uint32_t i = 0; i + less < p->n; i++)
    {
        proj_t x = m->projs.at[p->first + i];
        const typeinfo_t *y = layout (baseof (t));

        switch (x.kind)
        {
        case p_deref:
            /* A value is the reference itself, and memory has it.  */
            if (!isvalue || i)
                at = loadfrom (e, t, at);

            if (isfat (t))
                at = e.b.CreateExtractValue (at, 0);

            t = y->of;
            break;

        case p_index:
        {
            const local_t *l = m->locals.at + x.a;
            Value *n = l->isvalue ? e.locals[x.a]
                                  : loadfrom (e, l->type, e.locals[x.a]);

            t = y->of;
            at = e.b.CreateInBoundsGEP (
                ArrayType::get (e.b.getInt8Ty (), layout (t)->size), at, n);
            break;
        }

        default:
            at = offset (e, at, itemof (y->places, x.a));
            t = itemof (y->fields, x.a);
        }
    }

    return at;
}

/* Return the value of PLACE, or its address if it is not a scalar.  */
static Value *
read (emitter_t &e, uint32_t place)
{
    const place_t *p = e.mir->places.at + place;

    if (!p->n && e.mir->locals.at[p->local].isvalue)
        return e.locals[p->local];

    Value *at = address (e, place);

    return isscalar (p->type) ? loadfrom (e, p->type, at) : at;
}

/* Return O, or its address if it is not a scalar.  */
Value *
operand (emitter_t &e, opnd_t o)
{
    return kindof (o) == v_const ? constant (e, indexof (o))
                                 : read (e, indexof (o));
}

/* Set PLACE to V, which is an address if it is not a scalar.  */
void
write (emitter_t &e, uint32_t place, Value *v)
{
    const place_t *p = e.mir->places.at + place;

    if (!p->n && e.mir->locals.at[p->local].isvalue)
        e.locals[p->local] = v;
    else if (isscalar (p->type))
        storeto (e, p->type, v, address (e, place));
    else if (layout (p->type)->size)
        copy (e, p->type, v, address (e, place));
}
