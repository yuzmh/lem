/* func.cc - Whole functions.

   Part of the LEM project, under the MIT License.
   SPDX-License-Identifier: MIT.  */

#include "emit/emit.h"

/* Give the parameters and the other locals their places.  */
static void
setlocals (emitter_t &e)
{
    const mir_t *m = e.mir;
    const instinfo_t *x = insts.at + e.inst;
    auto *arg = e.f->arg_begin ();

    e.locals.assign (m->locals.n, nullptr);
    e.result = nullptr;

    if (!passed (e, x->result) && layout (x->result)->size)
        e.result = &*arg++;

    /* A large result is written where the caller wants it.  */
    e.locals[0] = e.result ? e.result : memory (e, x->result);

    each (t, x->params)
    {
        uint32_t l = i_t + 1;

        if (!layout (t)->size)
        {
            e.locals[l] = memory (e, t);
            continue;
        }

        Value *v = &*arg++;

        if (isfat (t))
            v = both (e, v, &*arg++);

        if (m->locals.at[l].isvalue || !passed (e, t))
        {
            e.locals[l] = v;
            continue;
        }

        e.locals[l] = memory (e, t);

        if (isscalar (t))
            storeto (e, t, v, e.locals[l]);
        else
            e.b.CreateAlignedStore (v, e.locals[l], Align (layout (t)->align));
    }
}

/* Reserve memory for the locals that a place names.  Those that `ssa` replaced
   are not named any more.  */
static void
needlocal (emitter_t &e, uint32_t place)
{
    const place_t *p = e.mir->places.at + place;

    if (!e.locals[p->local] && !e.mir->locals.at[p->local].isvalue)
        e.locals[p->local] = memory (e, e.mir->locals.at[p->local].type);
}

static void
needopnd (mir_t *m, opnd_t *o, void *data)
{
    (void)m;

    if (kindof (*o) == v_copy || kindof (*o) == v_move)
        needlocal (*static_cast<emitter_t *> (data), indexof (*o));
}

/* Make the function I.  */
void
define (emitter_t &e, inst_t i, bool isown)
{
    const mir_t *m = insts.at[i].mir;

    e.inst = i;
    e.mir = m;
    e.check = 0;
    e.f = declare (e, i);

    if (!isown)
        e.f->setLinkage (GlobalValue::AvailableExternallyLinkage);
    else if (!insts.at[i].isshared)
    {
        e.f->setLinkage (GlobalValue::InternalLinkage);
        e.f->setVisibility (GlobalValue::DefaultVisibility);
    }

    BasicBlock *entry = BasicBlock::Create (e.c, "", e.f);

    e.blocks.assign (m->blocks.n, nullptr);
    e.ends.assign (m->blocks.n, nullptr);

    for (uint32_t k = 0; k < m->order.n; k++)
        e.blocks[m->order.at[k]] = BasicBlock::Create (e.c, "", e.f);

    e.b.SetInsertPoint (entry);
    setlocals (e);

    for (uint32_t k = 0; k < m->order.n; k++)
    {
        const block_t *x = m->blocks.at + m->order.at[k];

        for (uint32_t j = 0; j < x->stmts.n; j++)
        {
            stmt_t *s = x->stmts.at + j;

            if (s->dst)
                needlocal (e, s->dst);

            if (s->place)
                needlocal (e, s->place);

            eachopnd (const_cast<mir_t *> (m), s, needopnd, &e);
        }
    }

    e.b.CreateBr (e.blocks[1]);

    for (uint32_t k = 0; k < m->order.n; k++)
    {
        uint32_t number = m->order.at[k];
        const block_t *x = m->blocks.at + number;

        e.b.SetInsertPoint (e.blocks[number]);

        for (uint32_t j = 0; j < x->stmts.n; j++)
        {
            const stmt_t *s = x->stmts.at + j;

            if (s->kind == s_phi)
                write (e, s->dst,
                       e.b.CreatePHI (typeof_ (e, m->places.at[s->dst].type),
                                      x->from.n));
            else
                statement (e, s);

            /* The same numbers as in build/text.c.  */
            e.check += s->check == x_checked;
        }

        e.ends[number] = e.b.GetInsertBlock ();

        switch (x->end)
        {
        case e_goto:
            e.b.CreateBr (e.blocks[x->to[0]]);
            break;

        case e_if:
            if (x->to[0] == x->to[1])
                e.b.CreateBr (e.blocks[x->to[0]]);
            else
                e.b.CreateCondBr (operand (e, x->cond), e.blocks[x->to[0]],
                                  e.blocks[x->to[1]]);
            break;

        case e_return:
        {
            type_t t = insts.at[i].result;
            Type *p = passed (e, t);

            if (!p)
                e.b.CreateRetVoid ();
            else if (isscalar (t))
                e.b.CreateRet (loadfrom (e, t, e.locals[0]));
            else
                e.b.CreateRet (e.b.CreateAlignedLoad (
                    p, e.locals[0], Align (layout (t)->align)));
            break;
        }

        default:
            e.b.CreateUnreachable ();
        }
    }

    /* Now all values that come around loops are known.  */
    for (uint32_t k = 0; k < m->order.n; k++)
    {
        const block_t *x = m->blocks.at + m->order.at[k];

        for (uint32_t j = 0; j < x->stmts.n && x->stmts.at[j].kind == s_phi;
             j++)
        {
            const stmt_t *s = x->stmts.at + j;
            const uint32_t *list = m->lists.at + s->list;
            auto *phi = cast<PHINode> (e.locals[m->places.at[s->dst].local]);

            for (uint32_t n = 1; n < list[0]; n += 2)
                phi->addIncoming (list[n + 1]
                                      ? operand (e, list[n + 1])
                                      : PoisonValue::get (phi->getType ()),
                                  e.ends[list[n]]);
        }
    }
}
