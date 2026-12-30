/* debug.cc - What debuggers read: lines, functions, variables and types.

   Part of the LEM project, under the MIT License.
   SPDX-License-Identifier: MIT

   The language in it is Rust, as debuggers know no LEM.  Its types are almost
   the same, so they print enums with their values, and slices with a length.

   Only what a function uses gets a description, and each type once for each
   unit.  */

#include "llvm/BinaryFormat/Dwarf.h"
#include "llvm/IR/DIBuilder.h"
#include <unistd.h>

#include "emit/emit.h"

/* What the unit has described so far.  */
struct debug
{
    DIBuilder b;
    DICompileUnit *unit;
    DISubprogram *f = nullptr;
    DIFile *file = nullptr; /* That of the function.  */
    std::string folder;
    DenseMap<const file_t *, DIFile *> files;
    DenseMap<type_t, DIType *> types;
    DenseMap<decl_t, DIScope *> scopes;

    /* The variable for a name and its position, and where its value is.  */
    DenseMap<uint64_t, std::pair<DILocalVariable *, Value *>> locals;
    SmallVector<std::pair<uint32_t, Value *>> late;

    explicit debug (Module &m) : b (m)
    {
    }
};

/* Return the file at POS, whose line is LINE.  */
static DIFile *
fileof (debug_t &d, uint32_t pos, uint32_t *line, uint32_t *column)
{
    const file_t *f = fileat (pos ? pos : 1, line, column);
    DIFile *&to = d.files[f];

    if (!to)
        to = d.b.createFile (f->path, d.folder);

    if (!pos)
        *line = *column = 0;

    return to;
}

void
debugstart (emitter_t &e)
{
    char folder[4096];
    uint32_t line, column;

    if (!options.isdebug)
        return;

    e.d = new debug (e.m);
    e.d->folder = getcwd (folder, sizeof folder) ? folder : ".";
    e.m.addModuleFlag (Module::Warning, "Debug Info Version",
                       DEBUG_METADATA_VERSION);
    e.m.addModuleFlag (Module::Max, "Dwarf Version", 5);

    decl_t first = 0;

    for (uint32_t i = 0; i < e.u->nown && !first; i++)
        first = insts.at[e.u->own[i]].decl;

    e.d->unit = e.d->b.createCompileUnit (
        DISourceLanguageName (dwarf::DW_LANG_Rust),
        fileof (*e.d, posof (first), &line, &column), "lem",
        options.level > l_min, "", 0, "", DICompileUnit::FullDebug, 0, true,
        false, DICompileUnit::DebugNameTableKind::None);
}

void
debugend (emitter_t &e)
{
    if (!e.d)
        return;

    e.d->b.finalize ();
    delete e.d;
    e.d = nullptr;
}

/* Return the module MOD.  */
static DIScope *
scopeof (debug_t &d, decl_t mod)
{
    if (!mod || !decls.at[mod].name)
        return d.unit;

    auto at = d.scopes.find (mod);

    if (at != d.scopes.end ())
        return at->second;

    DIScope *to = d.b.createNameSpace (scopeof (d, decls.at[mod].mod),
                                       textof (decls.at[mod].name), false);

    d.scopes[mod] = to;

    return to;
}

/* Types.  */

static DIType *describe (debug_t &d, type_t t);

/* Return the member NAME of SCOPE, a T that is AT bytes behind its start.  */
static Metadata *
memberof_ (debug_t &d, DIScope *scope, const char *name, type_t t, uint64_t at)
{
    const typeinfo_t *x = layout (t);

    return d.b.createMemberType (scope, name, d.unit->getFile (), 0,
                                 x->size * 8, x->align * 8, at * 8,
                                 DINode::FlagPublic, describe (d, t));
}

/* Return a new struct called NAME for T, without its members.  */
static DICompositeType *
whole (debug_t &d, DIScope *scope, const char *name, type_t t, DIFile *file,
       uint32_t line)
{
    const typeinfo_t *x = layout (t);

    return d.b.createStructType (scope, name, file, line, x->size * 8,
                                 x->align * 8, DINode::FlagPublic, nullptr,
                                 DINodeArray ());
}

/* Give the enum TO the variants of T.  */
static void
variants (debug_t &d, DICompositeType *to, type_t t)
{
    const typeinfo_t *x = layout (t);
    const niche_t *s = x->niche ? niches.at + x->niche : nullptr;
    type_t tag = !s                              ? tagof (t)
                 : types.at[s->as].kind == t_int ? s->as
                                                 : type_t (ty_usize);
    uint32_t bits = layout (tag)->size * 8;
    auto *number = d.b.createMemberType (
        to, "", d.unit->getFile (), 0, bits, bits, (uint64_t)x->tagat * 8,
        DINode::FlagArtificial, describe (d, tag));

    /* The large variant of an enum without a tag is that of all other values.
     */
    auto value = [&] (uint32_t v) -> Constant *
    {
        if (s && v == s->big)
            return nullptr;

        uint64_t is = s ? s->first + v - (v > s->big) : itemof (x->numbers, v);

        return ConstantInt::get (to->getContext (),
                                 APInt (bits, is, false, true));
    };

    SmallVector<Metadata *> all;
    auto *part = d.b.createVariantPart (
        to, "", d.unit->getFile (), 0, x->size * 8, x->align * 8,
        DINode::FlagZero, cast<DIDerivedType> (number), DINodeArray ());

    each (v, x->fields)
    {
        const char *name = partname (t, -1, i_v);
        auto *one = whole (d, to, name, t, d.unit->getFile (), 0);
        const typeinfo_t *y = layout (v);
        SmallVector<Metadata *> parts;

        each (f, y->fields)
            parts.push_back (
                memberof_ (d, one, partname (t, i_v, i_f), f,
                           itemof (x->places, i_v) + itemof (y->places, i_f)));

        d.b.replaceArrays (one, d.b.getOrCreateArray (parts));
        all.push_back (d.b.createVariantMemberType (
            part, name, d.unit->getFile (), 0, x->size * 8, x->align * 8, 0,
            value (i_v), DINode::FlagZero, one));
    }

    d.b.replaceArrays (part, d.b.getOrCreateArray (all));
    d.b.replaceArrays (to, d.b.getOrCreateArray ({ part }));
}

/* Return a description of T that nobody has made yet.  */
static DIType *
newtype (debug_t &d, type_t t)
{
    const typeinfo_t *x = layout (t);
    const char *name = typetext (t);
    uint32_t line = 0, column;
    DIFile *file = d.unit->getFile ();
    DIScope *scope = d.unit;
    unsigned bits = target.word * 8;

    if (x->decl && x->kind != t_dyn)
    {
        file = fileof (d, posof (x->decl), &line, &column);
        scope = scopeof (d, decls.at[x->decl].mod);
        name = lastname (name);
    }

    switch (x->kind)
    {
    case t_bool:
        return d.b.createBasicType (name, 8, dwarf::DW_ATE_boolean);

    case t_int:
        return d.b.createBasicType (name, x->bits,
                                    x->issigned ? dwarf::DW_ATE_signed
                                                : dwarf::DW_ATE_unsigned);

    case t_float:
        return d.b.createBasicType (name, x->size * 8, dwarf::DW_ATE_float);

    case t_fn:
        return d.b.createPointerType (
            d.b.createSubroutineType (d.b.getOrCreateTypeArray ({})), bits,
            bits, std::nullopt, name);

    case t_refine:
        return d.b.createTypedef (describe (d, x->of), name, file, line, scope);

    case t_atomic:
        return d.b.createTypedef (describe (d, x->of), name, file, line, scope);

    case t_array:
        return d.b.createArrayType (
            x->size * 8, x->align * 8, describe (d, x->of),
            d.b.getOrCreateArray (
                { d.b.getOrCreateSubrange (0, (int64_t)x->value) }));
    }

    if ((x->kind == t_ref || x->kind == t_ptr) && !isfat (t))
    {
        /* What it points to may have such a pointer itself.  */
        return d.b.createPointerType (describe (d, x->of), bits, bits,
                                      std::nullopt, name);
    }

    if (x->kind == t_enum)
    {
        bool isplain = true;

        each (v, x->fields)
            isplain &= !countof (types.at[v].args);

        if (isplain && x->size)
        {
            SmallVector<Metadata *> all;

            each (n, x->numbers)
                all.push_back (d.b.createEnumerator (
                    partname (t, -1, i_n),
                    APSInt (APInt ((unsigned)x->size * 8, n), true)));

            return d.b.createEnumerationType (
                scope, name, file, line, x->size * 8, x->align * 8,
                d.b.getOrCreateArray (all), describe (d, tagof (t)), 0, "",
                true);
        }
    }

    /* It can lead to itself, so it is known before its parts are.  */
    DICompositeType *to = whole (d, scope, name, t, file, line);
    SmallVector<Metadata *> all;

    d.types[t] = to;

    if (x->kind == t_ref || x->kind == t_ptr)
    {
        const typeinfo_t *of = types.at + x->of;
        bool isobject = of->kind == t_dyn;
        type_t element = of->kind == t_slice ? of->of : type_t (ty_u8);
        DIType *at = d.b.createPointerType (describe (d, element), bits, bits);

        all.push_back (d.b.createMemberType (
            to, isobject ? "pointer" : "data_ptr", file, 0, bits, bits,
            (uint64_t)0, DINode::FlagPublic, at));
        all.push_back (memberof_ (d, to, isobject ? "vtable" : "length",
                                  ty_usize, target.word));
    }
    else if (x->kind == t_enum && x->size)
    {
        variants (d, to, t);

        return to;
    }
    else
        each (f, x->fields)
            all.push_back (memberof_ (d, to, partname (t, -1, i_f), f,
                                      itemof (x->places, i_f)));

    d.b.replaceArrays (to, d.b.getOrCreateArray (all));

    return to;
}

/* Return the description of T.  */
static DIType *
describe (debug_t &d, type_t t)
{
    auto at = d.types.find (t);

    if (at != d.types.end ())
        return at->second;

    if (t == ty_never || t == ty_str || types.at[t].kind == t_dyn
        || types.at[t].kind == t_slice)
        return d.b.createUnspecifiedType (typetext (t));

    DIType *to = newtype (d, t);

    d.types[t] = to;

    return to;
}

/* Functions.  */

void
debugfunction (emitter_t &e)
{
    debug_t &d = *e.d;
    const instinfo_t *x = insts.at + e.inst;
    uint32_t line, column;
    SmallVector<Metadata *> sign;

    d.file = fileof (d, posof (x->decl), &line, &column);
    bool isunit = x->result == ty_unit;

    sign.push_back (isunit ? nullptr : describe (d, x->result));

    each (t, x->params)
        sign.push_back (describe (d, t));

    auto flags = DISubprogram::SPFlagDefinition;

    if (options.level > l_min)
        flags |= DISubprogram::SPFlagOptimized;

    if (e.f->hasLocalLinkage ())
        flags |= DISubprogram::SPFlagLocalToUnit;

    d.f = d.b.createFunction (
        x->decl ? scopeof (d, decls.at[x->decl].mod) : d.unit,
        x->decl && !decls.at[x->decl].impl ? lastname (x->name) : x->name,
        e.f->getName (), d.file, line,
        d.b.createSubroutineType (d.b.getOrCreateTypeArray (sign)), line,
        x->decl ? DINode::FlagPrototyped : DINode::FlagArtificial, flags);
    e.f->setSubprogram (d.f);
    d.locals.clear ();
    d.late.clear ();
    debugat (e, 0);
}

void
debugat (emitter_t &e, uint32_t pos)
{
    if (!e.d)
        return;

    debug_t &d = *e.d;
    uint32_t line, column;
    DIScope *scope = d.f;
    DIFile *file = fileof (d, pos, &line, &column);

    /* Small functions of other files may be in this one.  */
    if (pos && file != d.file)
        scope = d.b.createLexicalBlockFile (d.f, file);

    e.b.SetCurrentDebugLocation (DILocation::get (e.c, line, column, scope));
}

/* Tell that the variable V is in the memory AT from the start, or with ISFAR in
   the memory that AT has the address of.  */
static void
placed (emitter_t &e, DILocalVariable *v, Value *at, uint32_t line,
        DIScope *scope, bool isfar = false)
{
    DIBuilder &b = e.d->b;
    BasicBlock *first = &e.f->getEntryBlock ();
    auto *where = DILocation::get (e.c, line, 0, scope);
    auto *how = isfar ? b.createExpression ({ dwarf::DW_OP_deref })
                      : b.createExpression ();

    if (auto *end = first->getTerminatorOrNull ())
        b.insertDeclare (at, v, how, where, end->getIterator ());
    else
        b.insertDeclare (at, v, how, where, first);
}

/* Return the variable that is local L, with the memory for it if ISSTORED.  */
static std::pair<DILocalVariable *, Value *> *
variable (emitter_t &e, uint32_t l, bool isstored)
{
    debug_t &d = *e.d;
    const local_t *x = e.mir->locals.at + l;
    const instinfo_t *f = insts.at + e.inst;
    bool isself = f->part == g_next && l == 1;

    if ((!x->name && !isself) || !layout (x->type)->size)
        return nullptr;

    /* Each value of a name is a local of its own now.  */
    auto &to = d.locals[(uint64_t)x->name << 32 | x->pos];

    if (!to.first)
    {
        uint32_t line, column;
        DIFile *file = fileof (d, x->pos, &line, &column);
        DIType *t = describe (d, x->type);
        const char *name = isself ? "self" : textof (x->name);
        DIScope *scope = !x->pos || file == d.file
                             ? static_cast<DIScope *> (d.f)
                             : d.b.createLexicalBlockFile (d.f, file);

        to.first
            = x->isparam && l <= countof (f->params)
                  ? d.b.createParameterVariable (scope, name, l, file, line, t,
                                                 true)
                  : d.b.createAutoVariable (scope, name, file, line, t, true);

        if (isstored)
        {
            to.second = memory (e, x->type);
            placed (e, to.first, to.second, line, scope);
        }
    }

    return &to;
}

void
debuglocal (emitter_t &e, uint32_t l)
{
    if (!e.d || !e.locals[l] || e.mir->locals.at[l].isvalue)
        return;

    auto *v = variable (e, l, false);

    if (!v || v->second)
        return;

    Value *at = e.locals[l];

    v->second = at;

    /* A large parameter is an address in a register, which something else soon
       needs.  So keep that address in memory.  */
    if (isa<Argument> (at) && options.level <= l_min)
    {
        auto *kept = e.b.CreateAlloca (at->getType ());

        e.b.CreateStore (at, kept);
        placed (e, v->first, kept, v->first->getLine (), v->first->getScope (),
                true);

        return;
    }

    placed (e, v->first, at, v->first->getLine (), v->first->getScope ());
}

void
debugvalue (emitter_t &e, uint32_t l, Value *v)
{
    if (!e.d)
        return;

    /* Without the optimizer, a copy in memory can be read at any time.  */
    bool isstored = options.level <= l_min;

    if (isa<PHINode> (v)
        && e.b.GetInsertPoint () == e.b.GetInsertBlock ()->end ()
        && &e.b.GetInsertBlock ()->back () == v)
    {
        /* No other statement can be between those of this kind.  */
        e.d->late.push_back ({ l, v });

        return;
    }

    auto *x = variable (e, l, isstored);

    if (!x)
        return;

    if (isstored)
        storeto (e, e.mir->locals.at[l].type, v, x->second);
    else if (!x->second)
        e.d->b.insertDbgValueIntrinsic (
            isfat (e.mir->locals.at[l].type) ? half (e, v, 0) : v, x->first,
            isfat (e.mir->locals.at[l].type)
                ? e.d->b.createExpression (
                      { dwarf::DW_OP_LLVM_fragment, 0, target.word * 8u })
                : e.d->b.createExpression (),
            e.b.getCurrentDebugLocation (), e.b.GetInsertBlock ());
}

void
debuglate (emitter_t &e)
{
    if (!e.d || e.d->late.empty ())
        return;

    auto all = std::move (e.d->late);

    e.d->late.clear ();

    for (auto &x : all)
    {
        auto *v = variable (e, x.first, options.level <= l_min);

        if (v && options.level <= l_min)
            storeto (e, e.mir->locals.at[x.first].type, x.second, v->second);
        else if (v && !v->second && !isfat (e.mir->locals.at[x.first].type))
            e.d->b.insertDbgValueIntrinsic (
                x.second, v->first, e.d->b.createExpression (),
                e.b.getCurrentDebugLocation (), e.b.GetInsertBlock ());
    }
}

void
debugstatic (emitter_t &e, decl_t i, GlobalVariable *g)
{
    if (!e.d)
        return;

    uint32_t line, column;
    DIFile *file = fileof (*e.d, posof (i), &line, &column);

    g->addDebugInfo (e.d->b.createGlobalVariableExpression (
        scopeof (*e.d, decls.at[i].mod), textof (decls.at[i].name),
        g->getName (), file, line, describe (*e.d, decls.at[i].type), false));
}
