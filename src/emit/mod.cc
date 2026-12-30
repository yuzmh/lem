/* mod.cc - Whole units, from MIR to an object file.

   Part of the LEM project, under the MIT License.
   SPDX-License-Identifier: MIT.  */

#include "llvm/Bitcode/BitcodeWriterPass.h"
#include "llvm/IR/InstIterator.h"
#include "llvm/IR/LegacyPassManager.h"
#include "llvm/IR/Verifier.h"
#include "llvm/MC/MCSubtargetInfo.h"
#include "llvm/MC/TargetRegistry.h"
#include "llvm/Passes/PassBuilder.h"
#include "llvm/Support/TargetSelect.h"
#include "llvm/Target/TargetMachine.h"
#include "llvm/TargetParser/Host.h"
#include "llvm/Transforms/IPO/ThinLTOBitcodeWriter.h"
#include "llvm/Transforms/Scalar/EarlyCSE.h"
#include "llvm/Transforms/Scalar/SROA.h"
#include "llvm/Transforms/Utils/IntegerDivision.h"
#include <pthread.h>

#include "emit/emit.h"
#include <elf.h>

/* The processor that programs are for.  */
static struct
{
    std::string name, features;
    const Target *target;
    Triple triple;
} cpu;

/* Make the function that ends the program after a failed check: it prints text
   number K behind AT.  */
static void
makepanic (emitter_t &e)
{
    Type *i32 = e.b.getInt32Ty (), *word = e.word;
    Type *ptr = e.b.getPtrTy (), *none = e.b.getVoidTy ();
    auto *f = cast<Function> (
        e.m.getOrInsertFunction ("lem.panic",
                                 FunctionType::get (none, { ptr, i32 }, false))
            .getCallee ());
    Value *at = f->getArg (0), *k = f->getArg (1);

    f->setVisibility (GlobalValue::HiddenVisibility);
    f->addFnAttr (Attribute::Cold);
    f->addFnAttr (Attribute::NoInline);
    f->addFnAttr (Attribute::NoReturn);
    e.b.SetInsertPoint (BasicBlock::Create (e.c, "", f));

    Value *place = e.b.CreateGEP (i32, at, e.b.CreateZExtOrTrunc (k, word));
    Value *from = e.b.CreateLoad (i32, place);
    Value *to = e.b.CreateLoad (i32, e.b.CreateConstGEP1_64 (i32, place, 1));

    Value *text = e.b.CreateGEP (e.b.getInt8Ty (), at,
                                 e.b.CreateZExtOrTrunc (from, word));
    Value *size = e.b.CreateZExtOrTrunc (e.b.CreateSub (to, from), word);

    if (roleof (r_panic) && options.run == run_main)
        e.b.CreateCall (
            e.m.getOrInsertFunction (
                "lem.halt", FunctionType::get (none, { ptr, word }, false)),
            { text, size });
    else if (!target.haslibc)
        e.b.CreateIntrinsic (e.b.getVoidTy (), Intrinsic::trap, {});
    else
    {
        /* Windows counts bytes with an `int`.  */
        bool iswindows = target.system == os_windows;
        Type *count = iswindows ? i32 : word;

        e.b.CreateCall (
            e.m.getOrInsertFunction (
                iswindows ? "_write" : "write",
                FunctionType::get (count, { i32, ptr, count }, false)),
            { e.b.getInt32 (2), text, e.b.CreateTrunc (size, count) });
        e.b.CreateCall (
            e.m.getOrInsertFunction ("abort", FunctionType::get (none, false)));
    }

    e.b.CreateUnreachable ();
}

/* Make the function that prints an index and the length that it is not below.
 */
static void
makeindex (emitter_t &e)
{
    Type *i32 = e.b.getInt32Ty ();
    auto *f = cast<Function> (
        e.m.getOrInsertFunction (
               "lem.index",
               FunctionType::get (e.b.getVoidTy (), { e.word, e.word }, false))
            .getCallee ());

    f->setVisibility (GlobalValue::HiddenVisibility);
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

    for (const char *name : { "memcpy", "memmove" })
    {
        Function *f = begin (name, ptr, ptr);
        Value *to = f->getArg (0), *from = f->getArg (1);
        auto move = [&] (Value *i)
        {
            e.b.CreateStore (e.b.CreateLoad (i8, at (from, i)), at (to, i));
        };

        if (name[3] == 'm')
        {
            /* What overlaps behind its source is copied from the end.  */
            BasicBlock *up = BasicBlock::Create (e.c, "", f);
            BasicBlock *down = BasicBlock::Create (e.c, "", f);

            e.b.CreateCondBr (e.b.CreateICmpULT (from, to), down, up);
            e.b.SetInsertPoint (down);
            loop (f, true, move);
            e.b.CreateRet (to);
            e.b.SetInsertPoint (up);
        }

        loop (f, false, move);
        e.b.CreateRet (to);
    }

    Function *f = begin ("memset", ptr, i32);
    Value *byte = e.b.CreateTrunc (f->getArg (1), i8);

    loop (f, false,
          [&] (Value *i) { e.b.CreateStore (byte, at (f->getArg (0), i)); });
    e.b.CreateRet (f->getArg (0));

    for (const char *name : { "memcmp", "bcmp" })
    {
        f = begin (name, i32, ptr);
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
    }
}

/* Make `main`.  In a program of tests or benches, its arguments are the number
   of the function to run, and how often.  */
static void
makemain (emitter_t &e)
{
    Type *i32 = e.b.getInt32Ty (), *i64 = e.b.getInt64Ty ();
    Type *ptr = e.b.getPtrTy ();
    bool iswasi = target.system == os_wasi;
    auto *f = Function::Create (FunctionType::get (i32, { i32, ptr }, false),
                                Function::ExternalLinkage,
                                iswasi ? "__main_argc_argv" : "main", e.m);

    e.b.SetInsertPoint (BasicBlock::Create (e.c, "", f));

    if (options.run == run_main)
    {
        Function *start = declare (e, e.u->roots[0]);
        CallInst *c = e.b.CreateCall (start);
        Value *v = c;

        c->setCallingConv (start->getCallingConv ());
        e.b.CreateRet (v->getType () == i32 ? v : e.b.getInt32 (0));

        return;
    }

    auto number = e.m.getOrInsertFunction (
        "atoll", FunctionType::get (i64, { ptr }, false));
    Value *args[2];

    for (int i = 0; i < 2; i++)
        args[i] = e.b.CreateCall (
            number, { e.b.CreateLoad (ptr, e.b.CreateConstInBoundsGEP1_64 (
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

/* Find the processor.  */
static void
start ()
{
    std::string error;

    if (target.ishost)
    {
        InitializeNativeTarget ();
        InitializeNativeTargetAsmPrinter ();
        InitializeNativeTargetAsmParser ();
    }
    else
    {
        InitializeAllTargetInfos ();
        InitializeAllTargets ();
        InitializeAllTargetMCs ();
        InitializeAllAsmPrinters ();
        InitializeAllAsmParsers ();
    }

    cpu.triple = Triple (target.triple);
    cpu.target = TargetRegistry::lookupTarget (cpu.triple, error);

    if (!cpu.target)
        die ("%s", error.c_str ());

    /* `name+one-two` is a processor with ONE and without TWO, but the name can
       have a `-` itself.  */
    StringRef all = options.cpu;
    size_t plus = all.find ('+');

    cpu.name = all.take_front (plus).str ();
    cpu.features = target.features;

    auto add = [&] (const std::string &x)
    {
        cpu.features += (cpu.features.empty () ? "" : ",") + x;
    };

    if (cpu.name == "native")
    {
        cpu.name = sys::getHostCPUName ().str ();

        for (auto &x : sys::getHostCPUFeatures ())
            add ((x.second ? "+" : "-") + x.first ().str ());
    }

    for (size_t i = plus; i < all.size ();)
    {
        size_t end = std::min (all.find_first_of ("+-", i + 1), all.size ());

        add (all.slice (i, end).str ());
        i = end;
    }
}

/* Return whether LLVM only runs the few passes that pay most for their time.
   Debuggers find more of a program without them.  */
static bool
islight ()
{
    return options.level == l_min && !options.isdebug;
}

/* Return a new target machine for programs, or end.  */
static std::unique_ptr<TargetMachine>
newmachine ()
{
    static pthread_once_t once = PTHREAD_ONCE_INIT;
    TargetOptions how;

    pthread_once (&once, start);

    /* So the linker can leave out what nobody calls.  */
    how.FunctionSections = how.DataSections = options.level > l_min;

    how.MCOptions.ABIName = target.calls;

    /* The libraries for C of today do not look at the older section.  */
    how.UseInitArray = true;

    /* Without a system, a program lies where the linker puts it.  */
    bool isfixed = target.system == os_none || target.format == f_wasm;
    std::optional<CodeModel::Model> model;

    if (isfixed && target.object == EM_RISCV)
        model = CodeModel::Medium;

    std::unique_ptr<TargetMachine> tm (cpu.target->createTargetMachine (
        cpu.triple, cpu.name, cpu.features, how,
        isfixed ? Reloc::Static : Reloc::PIC_, model,
        options.level >= l_fast   ? CodeGenOptLevel::Aggressive
        : options.level == l_size ? CodeGenOptLevel::Default
        : islight ()              ? CodeGenOptLevel::Less
                                  : CodeGenOptLevel::None));

    if (!tm->getMCSubtargetInfo ().isCPUStringValid (cpu.name))
        die ("LLVM knows no processor `%s`", options.cpu);

    return tm;
}

/* Run the passes of LLVM, and write what the linker optimizes to OUT.  */
static void
optimize (Module &m, TargetMachine &tm, raw_ostream &out)
{
    PipelineTuningOptions how;
    bool isfast = options.level >= l_fast;

    how.LoopVectorization = how.SLPVectorization = how.LoopInterleaving
        = how.LoopUnrolling = isfast;
    how.MergeFunctions = !isfast;

    PassBuilder builder (&tm, how);
    LoopAnalysisManager loops;
    FunctionAnalysisManager functions;
    CGSCCAnalysisManager calls;
    ModuleAnalysisManager modules;
    ModulePassManager passes;
    auto level = isfast ? OptimizationLevel::O3 : OptimizationLevel::O2;

    builder.registerModuleAnalyses (modules);
    builder.registerCGSCCAnalyses (calls);
    builder.registerFunctionAnalyses (functions);
    builder.registerLoopAnalyses (loops);
    builder.crossRegisterProxies (loops, functions, calls, modules);

    if (islight ())
    {
        FunctionPassManager few;

        few.addPass (SROAPass (SROAOptions::ModifyCFG));
        few.addPass (EarlyCSEPass ());
        passes.addPass (createModuleToFunctionPassAdaptor (std::move (few)));
    }
    else if (options.lto == lto_thin)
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

/* Give each function what the passes have to know of the processor.  */
static void
setattributes (Module &m)
{
    for (Function &f : m)
    {
        if (f.isDeclaration ())
            continue;

        f.addFnAttr ("target-cpu", cpu.name);
        f.addFnAttr ("no-trapping-math", "true");
        f.addFnAttr ("min-legal-vector-width", "0");

        /* Those that a function asks for come last, so they count.  */
        std::string own
            = f.getFnAttribute ("target-features").getValueAsString ().str ();

        if (!cpu.features.empty ())
            f.addFnAttr ("target-features",
                         cpu.features + (own.empty () ? "" : ",") + own);

        if (options.level == l_size)
        {
            f.addFnAttr (Attribute::OptimizeForSize);
            f.addFnAttr (Attribute::MinSize);
        }

        if (options.isdebug)
            f.addFnAttr ("frame-pointer", "all");
    }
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

        if (GlobalVariable *old = m.getGlobalVariable (x->name))
        {
            old->replaceAllUsesWith (g);
            g->takeName (old);
            old->eraseFromParent ();
        }
        else
            g->setName (x->name);
    }
}

/* Set what M is for.  */
static void
aim (Module &m, TargetMachine &tm)
{
    m.setTargetTriple (tm.getTargetTriple ());
    m.setDataLayout (tm.createDataLayout ());

    if (*target.calls)
        m.addModuleFlag (Module::Error, "target-abi",
                         MDString::get (m.getContext (), target.calls));
}

extern "C" void
lem_texts (const texts_t *t, char **out, size_t *size)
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
lem_emit (const unit_t *u, char **out, size_t *size)
{
    LLVMContext c;
    Module m ("lem", c);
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

    debugstart (e);

    for (uint32_t i = 0; i < u->nown; i++)
        define (e, u->own[i], true);

    for (uint32_t i = 0; i < u->nseen; i++)
        define (e, u->seen[i], false);

    debugend (e);
    e.b.SetCurrentDebugLocation (DebugLoc ());

    if (u->nroots)
    {
        makepanic (e);

        if (!target.haslibc)
            makecopies (e);
        else if (options.level <= l_min && target.system != os_windows)
            makeindex (e);
    }

    if (u->hasmain)
        makemain (e);

    if (target.word < 8 || !target.haslibc)
        expanddivisions (m);

    setattributes (m);

    if (u->texts)
        addtexts (m, u->texts);

    /* ELF keeps one of several weak symbols, and the others need to be told
       that all copies are the same.  */
    if (target.format == f_coff || target.format == f_wasm)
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

    if (options.level > l_min || islight ())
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
