/* cpu.cc - Atomics and assembly.

   Part of the LEM project, under the MIT License.
   SPDX-License-Identifier: MIT.  */

#include "llvm/IR/InlineAsm.h"

#include "emit/emit.h"

/* Return the order of S.  */
static AtomicOrdering
orderof (const stmt_t *s)
{
    static const AtomicOrdering all[]
        = { AtomicOrdering::Monotonic, AtomicOrdering::Acquire,
            AtomicOrdering::Release, AtomicOrdering::AcquireRelease,
            AtomicOrdering::SequentiallyConsistent };

    return all[s->why];
}

void
atomic (emitter_t &e, const stmt_t *s)
{
    const mir_t *m = e.mir;
    AtomicOrdering order = orderof (s);

    if (s->op == at_fence)
    {
        e.b.CreateFence (order);
        return;
    }

    type_t t = types.at[baseof (m->places.at[s->place].type)].of;
    const typeinfo_t *x = layout (t);
    bool isbool = x->kind == t_bool;
    Type *type = isbool ? e.b.getInt8Ty () : typeof_ (e, t);
    Value *at = address (e, s->place), *v[2] = {}, *old = nullptr;
    Align align (x->align);

    for (int i = 0; i < 2; i++)
        if (opnd_t o = i ? s->b : s->a)
        {
            v[i] = operand (e, o);

            if (isbool)
                v[i] = e.b.CreateZExt (v[i], type);
        }

    switch (s->op)
    {
    case at_load:
    {
        LoadInst *i = e.b.CreateAlignedLoad (type, at, align);

        i->setAtomic (order);
        old = i;
        break;
    }

    case at_store:
        e.b.CreateAlignedStore (v[0], at, align)->setAtomic (order);
        break;

    case at_cas:
        old = e.b.CreateExtractValue (
            e.b.CreateAtomicCmpXchg (
                at, v[0], v[1], align, order,
                AtomicCmpXchgInst::getStrongestFailureOrdering (order)),
            0);
        break;

    default:
    {
        AtomicRMWInst::BinOp op
            = s->op == at_swap  ? AtomicRMWInst::Xchg
              : s->op == at_add ? AtomicRMWInst::Add
              : s->op == at_sub ? AtomicRMWInst::Sub
              : s->op == at_and ? AtomicRMWInst::And
              : s->op == at_or  ? AtomicRMWInst::Or
              : s->op == at_xor ? AtomicRMWInst::Xor
              : s->op == at_min
                  ? x->issigned ? AtomicRMWInst::Min : AtomicRMWInst::UMin
              : x->issigned ? AtomicRMWInst::Max
                            : AtomicRMWInst::UMax;

        old = e.b.CreateAtomicRMW (op, at, v[0], align, order);
    }
    }

    if (s->dst && old)
        write (e, s->dst,
               isbool ? e.b.CreateTrunc (old, e.b.getInt1Ty ()) : old);
}

void
assembly (emitter_t &e, const stmt_t *s)
{
    const mir_t *m = e.mir;
    const asm_t *x = asms.at + m->constants.at[indexof (s->a)].a;
    std::string text, how;
    SmallVector<Value *> args;
    SmallVector<Type *> params, results;
    list_t outs = s->dst ? types.at[m->places.at[s->dst].type].args : 0;

    /* A `$` is for operands, which this does not have.  */
    for (const char *c = textof (x->text); *c; c++)
        text += *c == '$' ? "$$" : std::string (1, *c);

    auto add = [&] (const char *kind, const char *name)
    {
        how += (how.empty () ? "" : ",") + std::string (kind) + "{" + name
               + "}";
    };

    for (uint32_t i = 0; i < x->out.n; i++)
    {
        add ("=", textof (x->out.at[i]));
        results.push_back (typeof_ (e, itemof (outs, i)));
    }

    for (uint32_t i = 0; i < x->in.n; i++)
    {
        add ("", textof (x->in.at[i]));
        args.push_back (operand (e, m->lists.at[s->list + 1 + i]));
        params.push_back (args.back ()->getType ());
    }

    each (c, x->clobbers)
        add ("~", textof (c));

    bool isx86 = e.m.getTargetTriple ().isX86 ();

    if (isx86)
        for (const char *c : { "dirflag", "fpsr", "flags" })
            add ("~", c);

    Type *result = results.empty ()       ? e.b.getVoidTy ()
                   : results.size () == 1 ? results[0]
                                          : StructType::get (e.c, results);
    auto *shape = FunctionType::get (result, params, false);
    CallInst *c = e.b.CreateCall (
        InlineAsm::get (shape, text, how, true, false,
                        isx86 ? InlineAsm::AD_Intel : InlineAsm::AD_ATT),
        args);

    c->setDoesNotThrow ();

    if (!s->dst)
        return;

    Value *to = address (e, s->dst);
    const typeinfo_t *t = layout (m->places.at[s->dst].type);

    for (uint32_t i = 0; i < results.size (); i++)
        storeto (e, itemof (outs, i),
                 results.size () == 1 ? c : e.b.CreateExtractValue (c, i),
                 offset (e, to, itemof (t->places, i)));
}
