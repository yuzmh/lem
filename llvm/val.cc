/* val.cc - Constants, places and operands.

   Part of the Melo project, under the MIT License.
   SPDX-License-Identifier: MIT.  */

#include "llvm/Transforms/Utils/ModuleUtils.h"

#include "emit.h"

/* Constants.  */

/* Return the address of DATA.  */
static Constant *
global (emitter_t &e, Constant *data, uint32_t align)
{
    auto *g = new GlobalVariable (e.m, data->getType (), true,
                                  GlobalValue::PrivateLinkage, data);

    g->setUnnamedAddr (GlobalValue::UnnamedAddr::Global);
    g->setAlignment (Align (std::max (align, 1u)));

    return g;
}

/* Return the address of these bytes.  */
Constant *
bytes (emitter_t &e, StringRef text, uint32_t align)
{
    return global (e, ConstantDataArray::getString (e.c, text, false), align);
}

/* Return the address of a table of functions.  */
static Constant *
tableof (emitter_t &e, uint32_t i)
{
    const table_t *t = tables.at + i;
    const char *name = mangled (
        't', print ("%s as %s", typetext (t->type), typetext (t->as) + 4));

    if (GlobalVariable *known = e.m.getGlobalVariable (name, true))
        return known;

    Constant *none = ConstantPointerNull::get (e.b.getPtrTy ());
    const typeinfo_t *of = layout (t->type);
    SmallVector<Constant *> all;

    all.push_back (t->end ? cast<Constant> (declare (e, t->end)) : none);
    all.push_back (e.b.getIntN (target.word * 8, of->size));
    all.push_back (e.b.getIntN (target.word * 8, of->align));

    each (f, t->all)
        all.push_back (f ? cast<Constant> (declare (e, f)) : none);

    Constant *init = ConstantStruct::getAnon (e.c, all);
    auto *g = new GlobalVariable (e.m, init->getType (), true,
                                  GlobalValue::PrivateLinkage, init, name);

    g->setUnnamedAddr (GlobalValue::UnnamedAddr::Global);

    return g;
}

/* Return the T at AT with all that it leads to.  */
static Constant *
dataof (emitter_t &e, type_t t, const char *at)
{
    addrs_t addrs = {};
    uint64_t size = layout (t)->size, done = 0;
    SmallVector<Constant *> parts;
    SmallVector<char, 64> turned;

    findaddrs (t, at, 0, &addrs);

    if (target.isbig)
    {
        turned.append (at, at + size);
        turn (t, turned.data ());
        at = turned.data ();
    }

    auto plain = [&] (uint64_t to)
    {
        if (to > done)
            parts.push_back (ConstantDataArray::getString (
                e.c, StringRef (at + done, to - done), false));
    };

    if (!addrs.n)
        return ConstantDataArray::getString (e.c, StringRef (at, size), false);

    for (uint32_t i = 0; i < addrs.n; i++)
    {
        const addr_t *a = addrs.at + i;

        plain (a->at);
        done = a->at + target.word;

        if (a->fn)
        {
            parts.push_back (declare (e, a->fn));
            continue;
        }

        parts.push_back (global (e, dataof (e, a->type, (const char *)a->to),
                                 layout (a->type)->align));

        if (a->table)
        {
            parts.push_back (tableof (e, a->table));
            done += target.word;
        }
    }

    plain (size);
    vecdrop (&addrs);

    /* All parts are where they were, without gaps.  */
    return ConstantStruct::getAnon (parts, true);
}

/* Statics of this size that repeat themselves are made when a program starts.
 */
constexpr uint64_t longest = 4096;

/* Return after how many bytes X, which is large, repeats itself, or 0.  */
static uint64_t
periodof (const blob_t *x)
{
    auto *at = static_cast<const char *> (x->at);

    for (uint64_t n = 1; n <= 16; n *= 2)
        if (x->size % n == 0 && !memcmp (at, at + n, x->size - n))
            return n;

    return 0;
}

/* Return whether X only has zeros.  */
static bool
isempty_ (const blob_t *x)
{
    auto *at = static_cast<const char *> (x->at);

    return !*at && !memcmp (at, at + 1, x->size - 1);
}

/* Fill G with the first N bytes of X before the program begins.  */
static void
repeat (emitter_t &e, GlobalVariable *g, const blob_t *x, uint64_t n)
{
    auto *f = Function::Create (FunctionType::get (e.b.getVoidTy (), false),
                                GlobalValue::LinkOnceODRLinkage,
                                g->getName () + ".start", e.m);
    IRBuilder<> b (BasicBlock::Create (e.c, "", f));
    BasicBlock *from = b.GetInsertBlock ();
    BasicBlock *body = BasicBlock::Create (e.c, "", f);
    BasicBlock *end = BasicBlock::Create (e.c, "", f);
    APInt bits (n * 8, 0);

    for (uint64_t i = n; i-- > 0;)
        bits = (bits << (n > 1 ? 8 : 0))
               | APInt (n * 8, static_cast<const uint8_t *> (x->at)[i]);

    /* Elsewhere it runs once for each part of the program that has it, which
       gives the same bytes.  */
    if (e.m.getTargetTriple ().supportsCOMDAT ())
    {
        g->setComdat (e.m.getOrInsertComdat (g->getName ()));
        f->setComdat (g->getComdat ());
    }

    f->setVisibility (GlobalValue::HiddenVisibility);
    f->setDoesNotThrow ();
    b.CreateBr (body);
    b.SetInsertPoint (body);

    PHINode *i = b.CreatePHI (b.getInt64Ty (), 2);
    Value *next = b.CreateNUWAdd (i, b.getInt64 (n));

    b.CreateAlignedStore (b.getInt (bits),
                          b.CreateInBoundsGEP (b.getInt8Ty (), g, i),
                          Align (std::min<uint64_t> (n, g->getAlignment ())));
    i->addIncoming (b.getInt64 (0), from);
    i->addIncoming (next, body);
    b.CreateCondBr (b.CreateICmpEQ (next, b.getInt64 (x->size)), end, body);
    b.SetInsertPoint (end);
    b.CreateRetVoid ();
    appendToGlobalCtors (e.m, f, 0, g);
}

/* Return the address of the static D.  */
static Constant *
staticof (emitter_t &e, decl_t d)
{
    list_t attrs = decls.at[d].attrs;
    const char *own = attrtext (attrs, name_name);
    bool isnamed = own || attrof (attrs, name_expose);
    const char *name = own       ? own
                       : isnamed ? textof (decls.at[d].name)
                                 : mangled ('s', declpath (d));
    const blob_t *x = blobs.at + decls.at[d].blob;

    if (decls.at[d].isextern && !own)
        name = textof (decls.at[d].name);

    if (GlobalVariable *known = e.m.getGlobalVariable (name))
        return known;

    if (decls.at[d].isextern)
        return new GlobalVariable (e.m, typeof_ (e, decls.at[d].type), false,
                                   GlobalValue::ExternalLinkage, nullptr, name);

    Constant *data
        = dataof (e, decls.at[d].type, static_cast<const char *> (x->at));

    /* A large one that repeats a few bytes would be most of the program, so it
       gets them when this starts.  */
    bool isown = attrof (attrs, name_thread) && target.haslibc;
    uint64_t period = !isown && x->size >= longest && !target.isbig
                              && !layout (decls.at[d].type)->haslink
                          ? periodof (x)
                          : 0;

    if (period)
        data = ConstantAggregateZero::get (data->getType ());

    /* Each unit has a copy, and the linker keeps one.  */
    bool isfree = layout (decls.at[d].type)->hasatomic || isvariable (d);
    auto *g = new GlobalVariable (e.m, data->getType (), !period && !isfree,
                                  GlobalValue::LinkOnceODRLinkage, data, name);

    g->setVisibility (GlobalValue::HiddenVisibility);
    g->setThreadLocal (isown);

    if (!isfree)
        g->setUnnamedAddr (GlobalValue::UnnamedAddr::Global);

    if (isnamed)
        g->setVisibility (GlobalValue::DefaultVisibility);

    if (isnamed || attrof (attrs, name_weak))
        g->setLinkage (GlobalValue::WeakAnyLinkage);

    if (const char *section = attrtext (attrs, name_section))
        g->setSection (section);

    g->setAlignment (Align (std::max (x->align, 1u)));

    if (period && !isempty_ (x))
        repeat (e, g, x, period);

    debugstatic (e, d, g);

    return g;
}

/* Return the T at AT, which is a reference to what lives forever.  */
static Value *
linkof (emitter_t &e, type_t t, const void *at)
{
    addrs_t addrs = {};

    findaddrs (t, at, 0, &addrs);

    addr_t a = addrs.at[0];
    uint64_t n = types.at[a.type].value;

    vecdrop (&addrs);

    Constant *to
        = global (e, dataof (e, a.type, static_cast<const char *> (a.to)),
                  layout (a.type)->align);

    if (!isfat (t))
        return to;

    return ConstantStruct::getAnon (
        { to, a.table ? tableof (e, a.table)
                      : static_cast<Constant *> (wordof (e, n)) });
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
    {
        StringRef text (textof (x->a), lenof (x->a));

        return ConstantStruct::getAnon (
            { bytes (e, text, 1), wordof (e, text.size ()) });
    }

    case c_blob:
        if (types.at[t].kind == t_ref)
            return linkof (e, t, blobs.at[x->a].at);

        return global (
            e, dataof (e, t, static_cast<const char *> (blobs.at[x->a].at)),
            blobs.at[x->a].align);

    case c_at:
        return global (e,
                       dataof (e, types.at[t].of,
                               static_cast<const char *> (blobs.at[x->a].at)),
                       blobs.at[x->a].align);

    case c_fn:
        return declare (e, x->a);

    case c_table:
        return tableof (e, x->a);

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

    if (type->isPointerTy ())
        return ConstantExpr::getIntToPtr (wordof (e, (uint64_t)x->bits), type);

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

    bool ispacked = false;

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
                at = half (e, at, 0);

            ispacked = false;
            t = y->of;
            break;

        case p_index:
        {
            const local_t *l = m->locals.at + x.a;
            Value *n = l->isvalue ? e.locals[x.a]
                                  : loadfrom (e, l->type, e.locals[x.a]);

            t = y->of;
            at = sameelement (e, layout (t)->size, at, n);
            break;
        }

        default:
            ispacked |= y->ispacked;
            at = offset (e, at, itemof (y->places, x.a));
            t = itemof (y->fields, x.a);
        }
    }

    if (ispacked)
        e.loose.insert (at);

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
    {
        e.locals[p->local] = v;
        debugvalue (e, p->local, v);
    }
    else if (isscalar (p->type))
        storeto (e, p->type, v, address (e, place));
    else if (layout (p->type)->size)
        copy (e, p->type, v, address (e, place));
}
