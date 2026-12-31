/* cpu.cc - Atomics and assembly.

   Part of the Melo project, under the MIT License.
   SPDX-License-Identifier: MIT.  */

#include "llvm/IR/InlineAsm.h"

#include "emit/emit.h"

/* Return the order of S, the last value in its list.  One that is only known
   when the program runs, or that a load or a store cannot have, becomes the
   order that promises the most.  */
static AtomicOrdering
orderof (emitter_t &e, const stmt_t *s)
{
    static const AtomicOrdering all[]
        = { AtomicOrdering::Monotonic, AtomicOrdering::Acquire,
            AtomicOrdering::Release, AtomicOrdering::AcquireRelease,
            AtomicOrdering::SequentiallyConsistent };
    auto *known
        = dyn_cast<ConstantInt> (operand (e, e.mir->lists.at[s->list + 1]));
    uint64_t order = known ? known->getZExtValue () : (uint64_t)or_seqcst;

    if (order > or_seqcst
        || (s->op == at_load && (order == or_release || order == or_acqrel))
        || (s->op == at_store && (order == or_acquire || order == or_acqrel))
        || (s->op == at_fence && order == or_relaxed))
        order = or_seqcst;

    return all[order];
}

void
atomic (emitter_t &e, const stmt_t *s)
{
    const mir_t *m = e.mir;
    if (s->op == at_fence)
    {
        e.b.CreateFence (orderof (e, s));
        return;
    }

    type_t t = baseof (m->places.at[s->place].type);

    if (s->op >= at_peek)
    {
        Value *to = address (e, s->place);

        if (s->op == at_poke)
            storeto (e, t, operand (e, s->a), to, true);
        else
            write (e, s->dst, loadfrom (e, t, to, true));

        return;
    }

    AtomicOrdering order = orderof (e, s);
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

    /* LLVM writes `${1:w}` for `{0:w}`, and counts what comes out first.  */
    for (const char *c = textof (x->text); *c; c++)
        if (*c == '{' && c[1] >= '0' && c[1] <= '9')
        {
            char *end;
            uint32_t to = x->order.at[strtoul (c + 1, &end, 10)];

            text += "${" + std::to_string (to / 2 + (to % 2 ? 0 : x->out.n));
            c = end - 1;
        }
        else
            text += *c == '$' ? "$$" : std::string (1, *c);

    auto add = [&] (const std::string &what)
    {
        how += (how.empty () ? "" : ",") + what;
    };

    /* Return the register NAME for a T, or the letter for any of them.  */
    auto reg = [&] (sym_t name, Type *t) -> std::string
    {
        const Triple &to = e.m.getTargetTriple ();

        if (name != name_any)
            return "{" + std::string (textof (name)) + "}";

        return !t->isFloatingPointTy ()         ? "r"
               : to.isX86 ()                    ? "x"
               : to.isAArch64 () || to.isARM () ? "w"
                                                : "f";
    };

    for (uint32_t i = 0; i < x->out.n; i++)
    {
        results.push_back (typeof_ (e, itemof (outs, i)));

        std::string name = reg (x->out.at[i], results.back ());

        /* One that LLVM chooses is none of those that go in.  */
        add ((name[0] == '{' ? "=" : "=&") + name);
    }

    for (uint32_t i = 0; i < x->in.n; i++)
    {
        args.push_back (operand (e, m->lists.at[s->list + 1 + i]));

        std::string name = reg (x->in.at[i], args.back ()->getType ());

        add (x->ties.at[i] && name[0] != '{'
                 ? std::to_string (x->ties.at[i] - 1)
                 : name);
        params.push_back (args.back ()->getType ());
    }

    bool isfar = false;

    each (c, x->clobbers)
    {
        isfar |= c == name_memory;
        add ("~{" + std::string (textof (c)) + "}");
    }

    bool isx86 = e.m.getTargetTriple ().isX86 ();

    if (isx86)
        for (const char *c : { "dirflag", "fpsr", "flags" })
            add (std::string ("~{") + c + "}");

    Type *result = results.empty ()       ? e.b.getVoidTy ()
                   : results.size () == 1 ? results[0]
                                          : StructType::get (e.c, results);
    auto *shape = FunctionType::get (result, params, false);
    CallInst *c = e.b.CreateCall (
        InlineAsm::get (shape, text, how, true, false,
                        isx86 ? InlineAsm::AD_Intel : InlineAsm::AD_ATT),
        args);

    c->setDoesNotThrow ();

    if (!isfar)
        c->setMemoryEffects (MemoryEffects::inaccessibleOrArgMemOnly ());

    if (!s->dst)
        return;

    Value *to = address (e, s->dst);
    const typeinfo_t *t = layout (m->places.at[s->dst].type);

    for (uint32_t i = 0; i < results.size (); i++)
        storeto (e, itemof (outs, i),
                 results.size () == 1 ? c : e.b.CreateExtractValue (c, i),
                 offset (e, to, itemof (t->places, i)));
}
