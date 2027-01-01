/* func.cc - Whole functions.

   Part of the Melo project, under the MIT License.
   SPDX-License-Identifier: MIT.  */

#include "llvm/emit.h"

/* Give the parameters and the other locals their places.  */
static void
setlocals (emitter_t &e)
{
    const mir_t *m = e.mir;
    const instinfo_t *x = insts.at + e.inst;
    auto *arg = e.f->arg_begin ();

    e.locals.assign (m->locals.n, nullptr);
    e.loose.clear ();
    e.result = nullptr;

    if (!resultof (e, x->result) && layout (x->result)->size)
        e.result = &*arg++;

    /* A large result is written where the caller wants it.  */
    if (e.result)
        e.locals[0] = e.result;

    each (t, x->params)
    {
        uint32_t l = i_t + 1;

        if (!layout (t)->size)
        {
            e.locals[l] = memory (e, t);
            continue;
        }

        parts_t all = partsof_ (e, t);

        if (all.empty ())
        {
            e.locals[l] = &*arg++;
            continue;
        }

        if (isscalar (t))
        {
            Value *v = &*arg++;

            if (isfat (t))
                v = both (e, v, &*arg++);

            e.locals[l] = v;

            if (m->locals.at[l].isvalue)
                continue;

            e.locals[l] = memory (e, t);
            storeto (e, t, v, e.locals[l]);
            continue;
        }

        e.locals[l] = memory (e, t);

        for (const part_t &p : all)
            storepart (e, t, p, &*arg++, e.locals[l]);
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

/* Tell LLVM what the program says of the end B of the block X.  */
static void
hint (emitter_t &e, Instruction *b, const block_t *x)
{
    MDBuilder md (e.c);
    SmallVector<Metadata *> all = { nullptr };
    auto add = [&] (const char *name, Constant *v)
    {
        all.push_back (MDNode::get (
            e.c, { MDString::get (e.c, name), ConstantAsMetadata::get (v) }));
    };

    if (x->odds)
        b->setMetadata (LLVMContext::MD_prof,
                        x->odds == 1 ? md.createLikelyBranchWeights ()
                                     : md.createUnlikelyBranchWeights ());

    if (x->hints.vector)
        add ("llvm.loop.vectorize.enable", e.b.getTrue ());

    if (x->hints.vector && x->hints.vector < 255)
        add ("llvm.loop.vectorize.width", e.b.getInt32 (x->hints.vector));

    if (x->hints.unroll)
        add ("llvm.loop.unroll.count", e.b.getInt32 (x->hints.unroll));

    if (all.size () == 1)
        return;

    /* Such a node is its own first part, so that no two loops are one.  */
    MDNode *loop = MDNode::getDistinct (e.c, all);

    loop->replaceOperandWith (0, loop);
    b->setMetadata (LLVMContext::MD_loop, loop);
}

/* Return the comparison with a constant at the end of block B that decides
   where it goes, or NULL.  */
static const stmt_t *
decider (const mir_t *m, uint32_t b)
{
    const block_t *x = m->blocks.at + b;

    if (x->end != e_if || x->odds || x->to[0] == x->to[1] || !x->stmts.n)
        return nullptr;

    const stmt_t *s = x->stmts.at + x->stmts.n - 1;

    if (s->kind != s_bin || s->op != o_eq || kindof (x->cond) == v_const
        || kindof (s->a) == v_const || kindof (s->b) != v_const)
        return nullptr;

    const place_t *a = m->places.at + indexof (s->a);
    const constant_t *c = m->constants.at + indexof (s->b);
    uint8_t kind = types.at[baseof (c->type)].kind;

    return !a->n && m->locals.at[a->local].isvalue && c->kind == c_bits
                   && !c->isfar && kind == t_int
                   && m->places.at[indexof (x->cond)].local
                          == m->places.at[s->dst].local
               ? s
               : nullptr;
}

/* Return whether block B has phis, which want each way to it only once.  */
static bool
hasphis (const mir_t *m, uint32_t b)
{
    const block_t *x = m->blocks.at + b;

    return x->stmts.n && x->stmts.at[0].kind == s_phi;
}

/* End block B, which compares a value with one constant after the other, with a
   switch.  Return false if it is none.  */
static bool
choose (emitter_t &e, uint32_t b)
{
    const mir_t *m = e.mir;
    const stmt_t *s = decider (m, b);
    SmallVector<uint32_t> chain, to;
    SmallVector<ConstantInt *> cases;

    if (!s)
        return false;

    uint32_t of = m->places.at[indexof (s->a)].local, next = b;

    for (; s; s = decider (m, next))
    {
        const block_t *x = m->blocks.at + next;

        if (m->places.at[indexof (s->a)].local != of
            || (next != b && (x->stmts.n != 1 || x->from.n != 1)))
            break;

        auto *c = dyn_cast<ConstantInt> (operand (e, s->b));

        if (!c || is_contained (cases, c)
            || (is_contained (to, x->to[0]) && hasphis (m, x->to[0])))
            break;

        chain.push_back (next);
        cases.push_back (c);
        to.push_back (x->to[0]);
        next = x->to[1];
    }

    /* The fast way of LLVM to make code knows no switches.  */
    if (cases.size () < (options.level > l_dev ? 3 : 8)
        || (is_contained (to, next) && hasphis (m, next)))
        return false;

    /* Those that nobody else reads are unused, and cost nothing.  */
    SmallVector<Value *> compared;

    for (ConstantInt *c : cases)
        compared.push_back (e.b.CreateICmpEQ (e.locals[of], c));

    SwitchInst *i
        = e.b.CreateSwitch (e.locals[of], e.blocks[next], cases.size ());

    for (size_t k = 0; k < cases.size (); k++)
    {
        i->addCase (cases[k], e.blocks[to[k]]);

        if (chain[k] == b)
            continue;

        /* A later choice may use the comparison again.  */
        const stmt_t *own = m->blocks.at[chain[k]].stmts.at;

        write (e, own->dst, compared[k]);
        e.ends[chain[k]] = e.ends[b];
        e.blocks[chain[k]]->eraseFromParent ();
        e.blocks[chain[k]] = nullptr;
    }

    return true;
}

/* Make the function I.  */
void
define (emitter_t &e, inst_t i, bool isown)
{
    const mir_t *m = insts.at[i].mir;

    e.inst = i;
    e.mir = m;
    e.check = 0;
    e.over = nullptr;
    e.places = nullptr;
    e.f = declare (e, i);

    if (!isown)
        e.f->setLinkage (GlobalValue::AvailableExternallyLinkage);
    else if (!insts.at[i].isshared && !insts.at[i].isnamed)
    {
        e.f->setLinkage (GlobalValue::InternalLinkage);
        e.f->setVisibility (GlobalValue::DefaultVisibility);
    }

    if (isown && insts.at[i].isweak)
        e.f->setLinkage (GlobalValue::WeakAnyLinkage);

    e.blocks.assign (m->blocks.n, nullptr);
    e.ends.assign (m->blocks.n, nullptr);

    for (uint32_t k = 0; k < m->order.n; k++)
        e.blocks[m->order.at[k]] = BasicBlock::Create (e.c, "", e.f);

    /* Nothing leads back to the first block.  */
    e.b.SetInsertPoint (e.blocks[1]);

    if (e.d)
        debugfunction (e);

    setlocals (e);

    eachblock (n, m)
    {
        const block_t *x = m->blocks.at + n;

        eachstmt (s, x)
        {
            if (s->dst)
                needlocal (e, s->dst);

            if (s->place)
                needlocal (e, s->place);

            eachopnd (const_cast<mir_t *> (m), s, needopnd, &e);
        }
    }

    if (e.d)
        for (uint32_t l = 1; l < m->locals.n; l++)
        {
            debuglocal (e, l);

            if (m->locals.at[l].isparam && m->locals.at[l].isvalue)
                debugvalue (e, l, e.locals[l]);
        }

    eachblock (number, m)
    {
        const block_t *x = m->blocks.at + number;

        /* It is a part of a switch.  */
        if (e.ends[number])
            continue;

        e.b.SetInsertPoint (e.blocks[number]);

        uint32_t nphis = 0;

        while (nphis < x->stmts.n && x->stmts.at[nphis].kind == s_phi)
        {
            const place_t *p = m->places.at + x->stmts.at[nphis++].dst;

            e.locals[p->local]
                = e.b.CreatePHI (typeof_ (e, p->type), x->from.n);
        }

        /* Nothing can be between them, also not what a debugger reads.  */
        for (uint32_t k = 0; k < nphis; k++)
        {
            uint32_t l = m->places.at[x->stmts.at[k].dst].local;

            debugat (e, 0);
            debugvalue (e, l, e.locals[l]);
        }

        for (uint32_t k = nphis; k < x->stmts.n; k++)
        {
            const stmt_t *s = x->stmts.at + k;

            debugat (e, s->pos);
            statement (e, s);

            /* The same numbers as in text.c.  */
            e.check += s->check == x_checked;
        }

        e.ends[number] = e.b.GetInsertBlock ();

        switch (x->end)
        {
        case e_goto:
            hint (e, e.b.CreateBr (e.blocks[x->to[0]]), x);
            break;

        case e_if:
            if (choose (e, number))
                break;

            if (x->to[0] == x->to[1])
                e.b.CreateBr (e.blocks[x->to[0]]);
            else
                hint (e,
                      e.b.CreateCondBr (operand (e, x->cond),
                                        e.blocks[x->to[0]], e.blocks[x->to[1]]),
                      x);
            break;

        case e_return:
        {
            type_t t = insts.at[i].result;

            if (!resultof (e, t))
                e.b.CreateRetVoid ();
            else if (x->cond)
                e.b.CreateRet (operand (e, x->cond));
            else if (isscalar (t) || !e.locals[0])
                /* Nothing has set it, so nobody comes here.  */
                e.b.CreateUnreachable ();
            else
                e.b.CreateRet (gather (e, t, e.locals[0]));
            break;
        }

        default:
            e.b.CreateUnreachable ();
        }
    }

    /* Now all values that come around loops are known.  */
    eachblock (number, m)
    {
        const block_t *x = m->blocks.at + number;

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

    if (options.level > l_dev && !says (machine.fuse, "yes"))
        pairproducts (e, e.f);
}
