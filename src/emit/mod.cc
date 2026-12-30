/* mod.cc - Whole units, from MIR to an object file.

   Part of the LEM project, under the MIT License.
   SPDX-License-Identifier: MIT.  */

#include "llvm/Bitcode/BitcodeWriterPass.h"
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
#include <pthread.h>

#include "emit/emit.h"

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
    Type *i32 = e.b.getInt32Ty (), *i64 = e.b.getInt64Ty ();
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

    Value *place = e.b.CreateGEP (i32, at, e.b.CreateZExt (k, i64));
    Value *from = e.b.CreateLoad (i32, place);
    Value *to = e.b.CreateLoad (i32, e.b.CreateConstGEP1_64 (i32, place, 1));

    Value *text
        = e.b.CreateGEP (e.b.getInt8Ty (), at, e.b.CreateZExt (from, i64));
    Value *size = e.b.CreateZExt (e.b.CreateSub (to, from), i64);

    if (roleof (r_panic) && options.run == run_main)
        e.b.CreateCall (
            e.m.getOrInsertFunction (
                "lem.halt", FunctionType::get (none, { ptr, i64 }, false)),
            { text, size });
    else
    {
        e.b.CreateCall (
            e.m.getOrInsertFunction (
                "write", FunctionType::get (i64, { i32, ptr, i64 }, false)),
            { e.b.getInt32 (2), text, size });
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
    Type *i32 = e.b.getInt32Ty (), *i64 = e.b.getInt64Ty ();
    auto *f = cast<Function> (
        e.m.getOrInsertFunction (
               "lem.index",
               FunctionType::get (e.b.getVoidTy (), { i64, i64 }, false))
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

/* Make `main`.  In a program of tests or benches, its arguments are the number
   of the function to run, and how often.  */
static void
makemain (emitter_t &e)
{
    Type *i32 = e.b.getInt32Ty (), *i64 = e.b.getInt64Ty ();
    Type *ptr = e.b.getPtrTy ();
    auto *f = Function::Create (FunctionType::get (i32, { i32, ptr }, false),
                                Function::ExternalLinkage, "main", e.m);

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

    InitializeNativeTarget ();
    InitializeNativeTargetAsmPrinter ();
    InitializeNativeTargetAsmParser ();

    cpu.triple = Triple (sys::getDefaultTargetTriple ());
    cpu.target = TargetRegistry::lookupTarget (cpu.triple, error);

    if (!cpu.target)
        die ("%s", error.c_str ());

    cpu.name = options.cpu;

    if (cpu.name != "native")
        return;

    cpu.name = sys::getHostCPUName ().str ();

    for (auto &x : sys::getHostCPUFeatures ())
        cpu.features += (cpu.features.empty () ? "" : ",")
                        + std::string (x.second ? "+" : "-")
                        + x.first ().str ();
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

    std::unique_ptr<TargetMachine> tm (cpu.target->createTargetMachine (
        cpu.triple, cpu.name, cpu.features, how, Reloc::PIC_, std::nullopt,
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

extern "C" void
lem_emit (const unit_t *u, char **out, size_t *size)
{
    LLVMContext c;
    Module m ("lem", c);
    auto tm = newmachine ();
    bool istext = options.output == out_asm || options.output == out_llvm;

    c.setDiscardValueNames (!istext);
    m.setTargetTriple (tm->getTargetTriple ());
    m.setDataLayout (tm->createDataLayout ());
    m.setPICLevel (PICLevel::BigPIC);

    if (options.output != out_dyn)
        m.setPIELevel (PIELevel::Large);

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

        if (options.level <= l_min)
            makeindex (e);
    }

    if (u->hasmain)
        makemain (e);

    setattributes (m);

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
    {
        legacy::PassManager passes;

        if (tm->addPassesToEmitFile (passes, stream, nullptr,
                                     istext ? CodeGenFileType::AssemblyFile
                                            : CodeGenFileType::ObjectFile,
                                     true))
            die ("LLVM cannot make object files for this processor");

        passes.run (m);
    }

    *size = buffer.size ();
    *out = static_cast<char *> (malloc (buffer.size () + 1));

    if (!*out)
        die ("there is no memory");

    memcpy (*out, buffer.data (), buffer.size ());
}
