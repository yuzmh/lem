/* mod.cc - Whole units, from MIR to an object file.

   Part of the Melo project, under the MIT License.
   SPDX-License-Identifier: MIT.  */

#include "llvm/Bitcode/BitcodeWriterPass.h"
#include "llvm/IR/InstIterator.h"
#include "llvm/IR/LegacyPassManager.h"
#include "llvm/IR/Verifier.h"
#include "llvm/Passes/PassBuilder.h"
#include "llvm/Transforms/IPO/ThinLTOBitcodeWriter.h"
#include "llvm/Transforms/Scalar/EarlyCSE.h"
#include "llvm/Transforms/Scalar/SROA.h"
#include "llvm/Transforms/Utils/IntegerDivision.h"

#include "emit.h"
#include "ids.h"

/* The compiler in Melo has the same numbers.  */
#define same(name, number) static_assert ((int)name == number);
opids (same) typeids (same) operandids (same) stepids (same) stmtids (same)
    endids (same)
#undef same

    /* Let the linker keep one of the many copies of F.  */
    static void share (GlobalObject &f)
{
    f.setLinkage (GlobalValue::LinkOnceODRLinkage);
    f.setVisibility (GlobalValue::HiddenVisibility);
}

/* End the program at once.  */
static void
makestop (emitter_t &e)
{
    if (target.word == 2)
    {
        /* These have no instruction that stops them.  */
        BasicBlock *forever
            = BasicBlock::Create (e.c, "", e.b.GetInsertBlock ()->getParent ());

        e.b.CreateBr (forever);
        e.b.SetInsertPoint (forever);
        e.b.CreateBr (forever);

        return;
    }

    if (target.haslibc)
    {
        /* `abort` loses what the library for C keeps for the output.  */
        callto (e, "fflush", e.b.getInt32Ty (),
                { ConstantPointerNull::get (e.b.getPtrTy ()) });
        callto (e, "abort", e.b.getVoidTy (), {});
    }
    else
        e.b.CreateIntrinsic (e.b.getVoidTy (), Intrinsic::trap, {});

    e.b.CreateUnreachable ();
}

/* Call the function of the program for failed checks with TEXT and its SIZE. If
   it fails itself, or returns, the program ends.  */
static void
makehandler (emitter_t &e, Function *f, Value *text, Value *size)
{
    inst_t own = instof (roleof (r_panic), 0, 0);
    Type *i8 = e.b.getInt8Ty ();

    if (insts.at[own].effects & ef_panic)
    {
        auto *is
            = new GlobalVariable (e.m, i8, false, GlobalValue::ExternalLinkage,
                                  e.b.getInt8 (0), STOPS);
        BasicBlock *again = BasicBlock::Create (e.c, "", f);
        BasicBlock *first = BasicBlock::Create (e.c, "", f);

        share (*is);

        Value *old
            = e.b.CreateAtomicRMW (AtomicRMWInst::Xchg, is, e.b.getInt8 (1),
                                   Align (1), AtomicOrdering::Monotonic);

        e.b.CreateCondBr (e.b.CreateICmpEQ (old, e.b.getInt8 (0)), first,
                          again);
        e.b.SetInsertPoint (again);
        makestop (e);
        e.b.SetInsertPoint (first);
    }

    callto (e, HALT, e.b.getVoidTy (), { text, size });
    makestop (e);
}

/* End the program with TEXT and its SIZE, in the function F.  */
static void
makeend (emitter_t &e, Function *f, Value *text, Value *size)
{
    Type *i32 = e.b.getInt32Ty (), *word = e.word;

    if (roleof (r_panic) && options.run == run_main)
    {
        makehandler (e, f, text, size);

        return;
    }

    if (target.haslibc)
    {
        /* Windows counts bytes with an `int`.  */
        bool iswindows = target.iswindows;
        Type *count = iswindows ? i32 : word;

        callto (e, iswindows ? "_write" : "write", count,
                { e.b.getInt32 (2), text, e.b.CreateTrunc (size, count) });
    }

    makestop (e);
}

/* Begin the function F that ends the program.  */
static void
beginend (emitter_t &e, Function *f)
{
    share (*f);
    f->addFnAttr (Attribute::Cold);
    f->addFnAttr (Attribute::NoInline);
    f->addFnAttr (Attribute::NoReturn);
    e.b.SetInsertPoint (BasicBlock::Create (e.c, "", f));
}

/* Make the function that ends the program after a failed check.  It gets the
   address of a number, which says how far behind it the text for this is.  The
   next one tells the same of the next text.  */
static void
makepanic (emitter_t &e)
{
    Type *i32 = e.b.getInt32Ty (), *word = e.word;
    Function *f = e.m.getFunction (PANIC);
    Value *at = f->getArg (0);

    beginend (e, f);

    Value *from = e.b.CreateLoad (i32, at);
    Value *to = e.b.CreateLoad (i32, e.b.CreateConstGEP1_64 (i32, at, 1));
    Value *text = e.b.CreateGEP (e.b.getInt8Ty (), at,
                                 e.b.CreateZExtOrTrunc (from, word));
    Value *size = e.b.CreateZExtOrTrunc (
        e.b.CreateAdd (e.b.CreateSub (to, from), e.b.getInt32 (4)), word);

    makeend (e, f, text, size);
}

/* Make the function that ends the program with a text that it made.  */
static void
makesaid (emitter_t &e)
{
    Function *f = e.m.getFunction (SAID);

    beginend (e, f);
    makeend (e, f, f->getArg (0), f->getArg (1));
}

/* Make the function that prints an index and the length that it is not below.
 */
static void
makeindex (emitter_t &e)
{
    Type *i32 = e.b.getInt32Ty ();
    Function *f = e.m.getFunction (INDEX);

    share (*f);
    f->addFnAttr (Attribute::Cold);
    e.b.SetInsertPoint (BasicBlock::Create (e.c, "", f));
    e.b.CreateCall (
        e.m.getOrInsertFunction (
            "dprintf", FunctionType::get (i32, { i32, e.b.getPtrTy () }, true)),
        { e.b.getInt32 (2),
          e.b.CreateGlobalString ("the index is %lu, and the length %lu\n"),
          f->getArg (0), f->getArg (1) });
    e.b.CreateRetVoid ();
}

/* Make the function that multiplies numbers of 128 bits.  WebAssembly has no
   instruction for it, and LLVM calls this for each product that may need it.
   It gets both numbers in halves.  */
static void
makeproduct (emitter_t &e)
{
    Type *i64 = e.b.getInt64Ty ();
    auto *f = Function::Create (
        FunctionType::get (e.b.getVoidTy (),
                           { e.b.getPtrTy (), i64, i64, i64, i64 }, false),
        GlobalValue::WeakAnyLinkage, "__multi3", e.m);

    f->setVisibility (GlobalValue::HiddenVisibility);
    f->setDoesNotThrow ();
    f->addParamAttr (0,
                     Attribute::getWithStructRetType (e.c, e.b.getInt128Ty ()));

    /* A pass would find the product in this, and call the function itself.  */
    f->addFnAttr (Attribute::OptimizeNone);
    f->addFnAttr (Attribute::NoInline);
    e.b.SetInsertPoint (BasicBlock::Create (e.c, "", f));

    Value *a = f->getArg (1), *b = f->getArg (3);
    auto low = [&] (Value *x)
    {
        return e.b.CreateAnd (x, 0xffffffff);
    };
    auto high = [&] (Value *x)
    {
        return e.b.CreateLShr (x, 32);
    };
    auto add = [&] (Value *x, Value *y)
    {
        return e.b.CreateAdd (x, y);
    };
    auto by = [&] (Value *x, Value *y)
    {
        return e.b.CreateMul (x, y);
    };

    Value *least = by (low (a), low (b));
    Value *middle = add (by (high (a), low (b)), high (least));
    Value *other = add (by (low (a), high (b)), low (middle));
    Value *top
        = add (add (by (high (a), high (b)), high (middle)), high (other));

    top = add (top, add (by (a, f->getArg (4)), by (f->getArg (2), b)));
    e.b.CreateAlignedStore (
        e.b.CreateOr (low (least), e.b.CreateShl (other, 32)), f->getArg (0),
        Align (8));
    e.b.CreateAlignedStore (
        top, e.b.CreateConstInBoundsGEP1_32 (i64, f->getArg (0), 1), Align (8));
    e.b.CreateRetVoid ();
}

/* Make the functions that LLVM calls for memory, for a program without a
   library for C.  They are weak, so a program can have faster ones.  */
static void
makecopies (emitter_t &e)
{
    Type *ptr = e.b.getPtrTy (), *i8 = e.b.getInt8Ty ();
    Type *i32 = e.b.getInt32Ty ();
    Value *zero = wordof (e, 0), *one = wordof (e, 1);

    auto begin = [&] (const char *name, Type *of, Type *second)
    {
        auto *f = Function::Create (
            FunctionType::get (of, { ptr, second, e.word }, false),
            GlobalValue::WeakAnyLinkage, name, e.m);

        f->setVisibility (GlobalValue::HiddenVisibility);
        f->setDoesNotThrow ();

        /* Its loop must not become a call of itself.  */
        f->addFnAttr ("no-builtins");
        f->addFnAttr (Attribute::NoInline);
        e.b.SetInsertPoint (BasicBlock::Create (e.c, "", f));

        return f;
    };

    /* Run STEP for N numbers, which are counted up or down.  */
    auto loop = [&] (Function *f, bool isdown, auto step)
    {
        Value *n = f->getArg (2);
        BasicBlock *from = e.b.GetInsertBlock ();
        BasicBlock *body = BasicBlock::Create (e.c, "", f);
        BasicBlock *end = BasicBlock::Create (e.c, "", f);

        e.b.CreateCondBr (e.b.CreateICmpEQ (n, zero), end, body);
        e.b.SetInsertPoint (body);

        PHINode *k = e.b.CreatePHI (e.word, 2);
        Value *less = e.b.CreateSub (n, k);

        k->addIncoming (zero, from);
        step (isdown ? e.b.CreateSub (less, one) : k);

        Value *next = e.b.CreateAdd (k, one);

        k->addIncoming (next, e.b.GetInsertBlock ());
        e.b.CreateCondBr (e.b.CreateICmpEQ (next, n), end, body);
        e.b.SetInsertPoint (end);
    };

    auto at = [&] (Value *p, Value *i)
    {
        return e.b.CreateGEP (i8, p, i);
    };

    /* `memcpy` and `bcmp` are other names of what does a little more.  */
    auto rename = [&] (const char *name, Function *f)
    {
        GlobalAlias::create (f->getValueType (), f->getAddressSpace (),
                             GlobalValue::WeakAnyLinkage, name, f, &e.m)
            ->setVisibility (GlobalValue::HiddenVisibility);
    };

    Function *f = begin ("memmove", ptr, ptr);
    auto move = [&] (Value *i)
    {
        e.b.CreateStore (e.b.CreateLoad (i8, at (f->getArg (1), i)),
                         at (f->getArg (0), i));
    };

    /* What overlaps behind its source is copied from the end.  */
    BasicBlock *up = BasicBlock::Create (e.c, "", f);
    BasicBlock *down = BasicBlock::Create (e.c, "", f);

    e.b.CreateCondBr (e.b.CreateICmpULT (f->getArg (1), f->getArg (0)), down,
                      up);
    e.b.SetInsertPoint (down);
    loop (f, true, move);
    e.b.CreateRet (f->getArg (0));
    e.b.SetInsertPoint (up);
    loop (f, false, move);
    e.b.CreateRet (f->getArg (0));
    rename ("memcpy", f);

    if (target.format == f_wasm)
        makeproduct (e);

    f = begin ("memset", ptr, i32);
    Value *byte = e.b.CreateTrunc (f->getArg (1), i8);

    loop (f, false,
          [&] (Value *i) { e.b.CreateStore (byte, at (f->getArg (0), i)); });
    e.b.CreateRet (f->getArg (0));

    f = begin ("memcmp", i32, ptr);
    loop (f, false,
          [&] (Value *i)
          {
              Value *a = e.b.CreateZExt (
                  e.b.CreateLoad (i8, at (f->getArg (0), i)), i32);
              Value *b = e.b.CreateZExt (
                  e.b.CreateLoad (i8, at (f->getArg (1), i)), i32);
              BasicBlock *other = BasicBlock::Create (e.c, "", f);
              BasicBlock *same = BasicBlock::Create (e.c, "", f);

              e.b.CreateCondBr (e.b.CreateICmpEQ (a, b), same, other);
              e.b.SetInsertPoint (other);
              e.b.CreateRet (e.b.CreateSub (a, b));
              e.b.SetInsertPoint (same);
          });
    e.b.CreateRet (e.b.getInt32 (0));
    rename ("bcmp", f);
}

/* Make `main`, which keeps its arguments for `std`.  In a program of tests or
   benches, its arguments are the number of the function to run, and how often.
 */
static void
makemain (emitter_t &e)
{
    Type *i32 = e.b.getInt32Ty (), *i64 = e.b.getInt64Ty ();
    Type *ptr = e.b.getPtrTy ();
    auto *f = Function::Create (
        FunctionType::get (i32, { i32, ptr }, false), Function::ExternalLinkage,
        target.iswasi ? "__main_argc_argv" : "main", e.m);

    e.b.SetInsertPoint (BasicBlock::Create (e.c, "", f));

    /* Whoever reads the arguments has the same variable, but weak, as a library
       that C calls has no such start.  */
    if (decl_t d = roleof (r_args))
    {
        const char *name = attrtext (D (d)->attrs, name_name);
        GlobalVariable *args = e.m.getNamedGlobal (name);

        if (!args)
            args = new GlobalVariable (
                e.m, ptr, false, GlobalValue::ExternalLinkage,
                ConstantPointerNull::get (cast<PointerType> (ptr)), name);

        args->setLinkage (GlobalValue::ExternalLinkage);
        e.b.CreateStore (f->getArg (1), args);
    }

    if (options.run == run_main)
    {
        Function *start = declare (e, e.u->roots[0]);
        CallInst *c = e.b.CreateCall (start);
        Value *v = c;

        c->setCallingConv (start->getCallingConv ());
        e.b.CreateRet (v->getType () == i32 ? v : e.b.getInt32 (0));

        return;
    }

    Value *args[2];

    for (int i = 0; i < 2; i++)
        args[i]
            = callto (e, "atoll", i64,
                      { e.b.CreateLoad (ptr, e.b.CreateConstInBoundsGEP1_64 (
                                                 ptr, f->getArg (1), i + 1)) });

    BasicBlock *other = BasicBlock::Create (e.c, "", f);
    SwitchInst *which = e.b.CreateSwitch (args[0], other, e.u->nroots);

    e.b.SetInsertPoint (other);
    e.b.CreateRet (e.b.getInt32 (2));

    for (uint32_t i = 0; i < e.u->nroots; i++)
    {
        BasicBlock *before = which->getParent ();
        BasicBlock *body = BasicBlock::Create (e.c, "", f);
        BasicBlock *end = BasicBlock::Create (e.c, "", f);

        which->addCase (e.b.getInt64 (i), body);
        e.b.SetInsertPoint (body);

        PHINode *n = e.b.CreatePHI (i64, 2);
        Function *one = declare (e, e.u->roots[i]);
        CallInst *c = e.b.CreateCall (one);

        c->setCallingConv (one->getCallingConv ());

        /* What a bench computes must not look useless.  */
        c->addFnAttr (Attribute::NoInline);

        Value *left = e.b.CreateSub (n, e.b.getInt64 (1));

        n->addIncoming (args[1], before);
        n->addIncoming (left, body);
        e.b.CreateCondBr (e.b.CreateICmpNE (left, e.b.getInt64 (0)), body, end);
        e.b.SetInsertPoint (end);
        e.b.CreateRet (e.b.getInt32 (0));
    }
}

/* Run the passes of LLVM, and write what the linker optimizes to OUT.  */
static void
optimize (Module &m, TargetMachine &tm, raw_ostream &out)
{
    PipelineTuningOptions how;
    bool isfast = options.level >= l_max;

    how.LoopVectorization = how.SLPVectorization = how.LoopInterleaving
        = how.LoopUnrolling = isfast;
    how.MergeFunctions = !isfast;

    PassBuilder builder (&tm, how);
    LoopAnalysisManager loops;
    FunctionAnalysisManager functions;
    CGSCCAnalysisManager calls;
    ModuleAnalysisManager modules;
    ModulePassManager passes;
    /* With O2, short loops inside one another keep their indices and checks:
       `body` in the benches takes 1.6 times as long.  */
    auto level = isfast ? OptimizationLevel::O3 : OptimizationLevel::O2;

    builder.registerModuleAnalyses (modules);
    builder.registerCGSCCAnalyses (calls);
    builder.registerFunctionAnalyses (functions);
    builder.registerLoopAnalyses (loops);
    builder.crossRegisterProxies (loops, functions, calls, modules);

    if (options.lto == lto_thin)
    {
        passes = builder.buildThinLTOPreLinkDefaultPipeline (level);
        passes.addPass (ThinLTOBitcodeWriterPass (out, nullptr));
    }
    else if (options.lto == lto_full)
    {
        passes = builder.buildLTOPreLinkDefaultPipeline (level);
        passes.addPass (BitcodeWriterPass (out));
    }
    else
        passes = builder.buildPerModuleDefaultPipeline (level);

    passes.run (m, modules);
}

/* Divide numbers of 128 bits with instructions.  LLVM calls a function for
   them, which only the systems of 64 bits have.  */
static void
expanddivisions (Module &m)
{
    SmallVector<BinaryOperator *> all;

    for (Function &f : m)
        for (Instruction &i : instructions (f))
            if (auto *x = dyn_cast<BinaryOperator> (&i);
                x && x->isIntDivRem () && x->getType ()->isIntegerTy (128))
                all.push_back (x);

    for (BinaryOperator *x : all)
        if (x->getOpcode () == Instruction::UDiv
            || x->getOpcode () == Instruction::SDiv)
            expandDivision (x);
        else
            expandRemainder (x);
}

/* Write M as an object file, or as assembly, to OUT.  */
static void
finish (Module &m, TargetMachine &tm, raw_pwrite_stream &out, bool istext)
{
    legacy::PassManager passes;

    if (tm.addPassesToEmitFile (passes, out, nullptr,
                                istext ? CodeGenFileType::AssemblyFile
                                       : CodeGenFileType::ObjectFile,
                                true))
        die ("LLVM cannot make object files for this processor");

    passes.run (m);
}

/* Give the caller of the library what is in BUFFER.  */
static void
give (const SmallVectorImpl<char> &buffer, char **out, size_t *size)
{
    *size = buffer.size ();
    *out = static_cast<char *> (malloc (buffer.size () + 1));

    if (!*out)
        die ("there is no memory");

    memcpy (*out, buffer.data (), buffer.size ());
}

/* Add the texts T to M, where the checks may name them already.  */
static void
addtexts (Module &m, const texts_t *t)
{
    LLVMContext &c = m.getContext ();

    for (uint32_t i = 0; i < t->marks.n; i++)
    {
        const mark_t *x = t->marks.at + i;
        const char *data = t->data.at + x->at;
        std::vector<uint32_t> places (x->n);
        size_t first = places.size () * sizeof places[0];

        memcpy (places.data (), data, first);

        Constant *all = ConstantStruct::getAnon (
            { ConstantDataArray::get (c, places),
              ConstantDataArray::getString (
                  c, StringRef (data + first, x->size - first), false) },
            true);
        auto *g = new GlobalVariable (m, all->getType (), true,
                                      GlobalValue::ExternalLinkage, all);

        g->setVisibility (GlobalValue::HiddenVisibility);
        g->setAlignment (Align (4));

        const char *name = x->name;

        if (GlobalVariable *old = m.getGlobalVariable (name))
        {
            old->replaceAllUsesWith (g);
            g->takeName (old);
            old->eraseFromParent ();
        }
        else
            g->setName (name);
    }
}

extern "C" void
melo_texts (const texts_t *t, char **out, size_t *size)
{
    LLVMContext c;
    Module m ("texts", c);
    auto tm = newmachine ();
    SmallString<0> buffer;
    raw_svector_ostream stream (buffer);

    aim (m, *tm);
    addtexts (m, t);
    finish (m, *tm, stream, false);
    give (buffer, out, size);
}

extern "C" void
melo_emit (const unit_t *u, char **out, size_t *size)
{
    LLVMContext c;
    Module m ("melo", c);
    auto tm = newmachine ();
    bool istext = options.output == out_asm || options.output == out_llvm;

    c.setDiscardValueNames (!istext);
    aim (m, *tm);

    if (tm->getRelocationModel () == Reloc::PIC_)
    {
        m.setPICLevel (PICLevel::BigPIC);

        if (options.output != out_dyn)
            m.setPIELevel (PIELevel::Large);
    }

    emitter_t e (u, c, m);
    FastMathFlags how;

    how.setAllowContract (says (machine.fuse, "yes"));
    e.b.setFastMathFlags (how);

    debugstart (e);

    for (uint32_t i = 0; i < u->nown; i++)
        define (e, u->own[i], true);

    for (uint32_t i = 0; i < u->nseen; i++)
        define (e, u->seen[i], false);

    debugend (e);
    e.b.SetCurrentDebugLocation (DebugLoc ());

    if (m.getFunction (PANIC))
        makepanic (e);

    if (m.getFunction (SAID))
        makesaid (e);

    if (m.getFunction (INDEX))
        makeindex (e);

    if (u->nroots && !target.haslibc)
        makecopies (e);

    if (u->hasmain)
        makemain (e);

    if (target.word < 8 || !target.haslibc)
        expanddivisions (m);

    setattributes (m);
    expandrounds (m, *tm);

    /* Call what is in a library by its address, and not by a jump to it.  */
    if (options.level > l_dev && target.format == f_elf && target.word == 8
        && target.haslibc && tm->getRelocationModel () == Reloc::PIC_)
    {
        m.setRtLibUseGOT ();

        for (Function &f : m)
            if (f.isDeclaration () && !f.isIntrinsic ()
                && f.hasDefaultVisibility ())
                f.addFnAttr (Attribute::NonLazyBind);
    }

    if (u->texts)
        addtexts (m, u->texts);

    /* The linker has to be told that all copies are the same.  */
    if (tm->getTargetTriple ().supportsCOMDAT ())
        for (GlobalObject &g : m.global_objects ())
            if (g.hasLinkOnceLinkage () && !g.hasComdat ())
                g.setComdat (m.getOrInsertComdat (g.getName ()));

#ifndef NDEBUG
    if (verifyModule (m, &errs ()))
        die ("the compiler made wrong code for LLVM");
#endif

    SmallString<0> buffer;
    raw_svector_ostream stream (buffer);
    bool islate = options.lto && !istext;

    if (options.level > l_dev)
        optimize (m, *tm, stream);

    if (options.output == out_llvm)
    {
        buffer.clear ();
        m.print (stream, nullptr);
    }
    else if (!islate)
        finish (m, *tm, stream, istext);

    give (buffer, out, size);
}
