/* module.cc - Modules, the passes of LLVM, and the linker.

   Part of the LEM project, under the MIT License.
   SPDX-License-Identifier: MIT.  */

#include "lld/Common/Driver.h"
#include "llvm/IR/LegacyPassManager.h"
#include "llvm/IR/Verifier.h"
#include "llvm/MC/TargetRegistry.h"
#include "llvm/Passes/PassBuilder.h"
#include "llvm/Support/TargetSelect.h"
#include "llvm/Target/TargetMachine.h"
#include "llvm/TargetParser/Host.h"
#include <pthread.h>

#include "emit/emit.h"

LLD_HAS_DRIVER (elf)

/* Make `main`, and what prints the text of a failed check.  */
static void
begin (emitter_t &e)
{
    Type *i32 = e.b.getInt32Ty (), *i64 = e.b.getInt64Ty ();
    Type *ptr = e.b.getPtrTy (), *none = e.b.getVoidTy ();
    Function *stop = e.m.getFunction ("lem.panic");

    if (!stop)
        stop = Function::Create (FunctionType::get (none, { ptr, i64 }, false),
                                 Function::ExternalLinkage, "lem.panic", e.m);

    stop->setVisibility (GlobalValue::HiddenVisibility);
    e.b.SetInsertPoint (BasicBlock::Create (e.c, "", stop));
    e.b.CreateCall (
        e.m.getOrInsertFunction (
            "write", FunctionType::get (i64, { i32, ptr, i64 }, false)),
        { e.b.getInt32 (2), stop->getArg (0), stop->getArg (1) });
    e.b.CreateCall (
        e.m.getOrInsertFunction ("abort", FunctionType::get (none, false)));
    e.b.CreateUnreachable ();

    auto *f = Function::Create (FunctionType::get (i32, { i32, ptr }, false),
                                Function::ExternalLinkage, "main", e.m);
    BasicBlock *entry = BasicBlock::Create (e.c, "", f);

    e.b.SetInsertPoint (entry);

    if (!e.u->istest)
    {
        Value *v = e.b.CreateCall (declare (e, e.u->tests[0]));

        e.b.CreateRet (v->getType () == i32 ? v : e.b.getInt32 (0));

        return;
    }

    /* The first argument is the number of the test.  */
    Value *at = e.b.CreateConstInBoundsGEP1_64 (ptr, f->getArg (1), 1);
    Value *n
        = e.b.CreateCall (e.m.getOrInsertFunction (
                              "atoi", FunctionType::get (i32, { ptr }, false)),
                          { e.b.CreateLoad (ptr, at) });
    BasicBlock *other = BasicBlock::Create (e.c, "", f);
    SwitchInst *which = e.b.CreateSwitch (n, other, e.u->ntests);

    e.b.SetInsertPoint (other);
    e.b.CreateRet (e.b.getInt32 (2));

    for (uint32_t i = 0; i < e.u->ntests; i++)
    {
        BasicBlock *one = BasicBlock::Create (e.c, "", f);

        which->addCase (e.b.getInt32 (i), one);
        e.b.SetInsertPoint (one);
        e.b.CreateCall (declare (e, e.u->tests[i]));
        e.b.CreateRet (e.b.getInt32 (0));
    }
}

static void
start ()
{
    InitializeNativeTarget ();
    InitializeNativeTargetAsmPrinter ();
}

/* Return a new target machine for programs, or end.  */
static std::unique_ptr<TargetMachine>
newmachine (bool isrelease)
{
    static pthread_once_t once = PTHREAD_ONCE_INIT;

    pthread_once (&once, start);

    Triple triple (sys::getDefaultTargetTriple ());
    std::string error;
    const Target *target = TargetRegistry::lookupTarget (triple, error);

    if (!target)
        die ("%s", error.c_str ());

    return std::unique_ptr<TargetMachine> (target->createTargetMachine (
        triple, "", "", TargetOptions (), Reloc::PIC_, std::nullopt,
        isrelease ? CodeGenOptLevel::Default : CodeGenOptLevel::None));
}

/* Run the passes of LLVM.  A build for development runs none.  */
static void
optimize (Module &m, TargetMachine &tm)
{
    PassBuilder builder (&tm);
    LoopAnalysisManager loops;
    FunctionAnalysisManager functions;
    CGSCCAnalysisManager calls;
    ModuleAnalysisManager modules;

    builder.registerModuleAnalyses (modules);
    builder.registerCGSCCAnalyses (calls);
    builder.registerFunctionAnalyses (functions);
    builder.registerLoopAnalyses (loops);
    builder.crossRegisterProxies (loops, functions, calls, modules);
    builder.buildPerModuleDefaultPipeline (OptimizationLevel::O2)
        .run (m, modules);
}

extern "C" void
lem_emit (const unit_t *u, char **out, size_t *size)
{
    LLVMContext c;
    Module m ("lem", c);
    auto tm = newmachine (u->isrelease);

    c.setDiscardValueNames (!u->isprinted);
    m.setTargetTriple (tm->getTargetTriple ());
    m.setDataLayout (tm->createDataLayout ());
    m.setPICLevel (PICLevel::BigPIC);
    m.setPIELevel (PIELevel::Large);

    emitter_t e (u, c, m);

    for (uint32_t i = 0; i < u->nown; i++)
        define (e, u->own[i], true);

    for (uint32_t i = 0; i < u->nseen; i++)
        define (e, u->seen[i], false);

    if (u->hasmain)
        begin (e);

#ifndef NDEBUG
    if (verifyModule (m, &errs ()))
        die ("the compiler made wrong code for LLVM");
#endif

    if (u->isrelease)
        optimize (m, *tm);

    if (u->isprinted)
        m.print (outs (), nullptr);

    SmallString<0> buffer;
    raw_svector_ostream stream (buffer);
    legacy::PassManager passes;

    if (tm->addPassesToEmitFile (passes, stream, nullptr,
                                 CodeGenFileType::ObjectFile, true))
        die ("LLVM cannot make object files for this processor");

    passes.run (m);
    *size = buffer.size ();
    *out = static_cast<char *> (malloc (buffer.size () + 1));

    if (!*out)
        die ("there is no memory");

    memcpy (*out, buffer.data (), buffer.size ());
}

extern "C" bool
lem_link (const char *const *args, size_t n)
{
    lld::Result r = lld::lldMain (ArrayRef<const char *> (args, n), outs (),
                                  errs (), { { lld::Gnu, &lld::elf::link } });

    return !r.retCode;
}
