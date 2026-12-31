/* mach.cc - The processor that programs are for, as LLVM knows it.

   Part of the LEM project, under the MIT License.
   SPDX-License-Identifier: MIT.  */

#include "llvm/MC/MCSubtargetInfo.h"
#include "llvm/MC/TargetRegistry.h"
#include "llvm/Support/TargetSelect.h"
#include "llvm/TargetParser/Host.h"
#include <pthread.h>

#include "emit/emit.h"
#include <elf.h>

static struct
{
    std::string name, features;
    const Target *target;
    Triple triple;
    std::unique_ptr<MCSubtargetInfo> known; /* All that there can be.  */
} cpu;

/* Return whether processors of the target can have the feature NAME.  */
static bool
hasfeature (StringRef name)
{
    return any_of (cpu.known->getAllProcessorFeatures (),
                   [&] (auto &f) { return name == f.key (); });
}

/* End if there is no processor or feature that somebody asks for.  */
static void
look ()
{
    if (machine.cpu && !cpu.known->isCPUStringValid (cpu.name))
        die ("there is no processor `%s` for %s; `-x %s -a list` shows them",
             cpu.name.c_str (), target.arch, target.name);

    for (const char *list : { machine.with, machine.without })
        for (StringRef x : split (list ? list : "", ','))
            if (!x.empty () && !hasfeature (x))
                die ("there is no feature `%s` for %s; `-x %s -i list` shows "
                     "them",
                     x.str ().c_str (), target.arch, target.name);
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
        die ("this LLVM makes no code for %s", target.name);

    cpu.known.reset (cpu.target->createMCSubtargetInfo (cpu.triple, "", ""));
    cpu.name = machine.cpu ? machine.cpu : target.cpu;
    cpu.features = target.features;

    auto add = [&] (char sign, StringRef x)
    {
        cpu.features += (cpu.features.empty () ? "" : ",") + (sign + x.str ());
    };

    if (cpu.name == "native")
    {
        cpu.name = sys::getHostCPUName ().str ();

        for (auto &x : sys::getHostCPUFeatures ())
            add (x.second ? '+' : '-', x.first ());
    }

    /* Some processors leave this to the ABI.  */
    if (machine.floats && *machine.floats == 's' && hasfeature ("soft-float"))
        add ('+', "soft-float");

    for (bool is : { true, false })
        if (const char *list = is ? machine.with : machine.without)
            for (StringRef x : split (list, ','))
                add (is ? '+' : '-', x);

    look ();
}

std::unique_ptr<TargetMachine>
newmachine ()
{
    static pthread_once_t once = PTHREAD_ONCE_INIT;
    TargetOptions how;

    pthread_once (&once, start);

    /* So the linker can leave out what nobody calls.  */
    how.FunctionSections = how.DataSections = options.level > l_dev;

    how.MCOptions.ABIName = target.calls;

    if (machine.floats)
        how.FloatABIType
            = *machine.floats == 'h' ? FloatABI::Hard : FloatABI::Soft;

    /* The libraries for C of today do not look at the older section.  */
    how.UseInitArray = true;

    /* Without a system, a program lies where the linker puts it.  */
    bool isfree = !strcmp (target.os, "none");
    bool isfixed = machine.reloc ? *machine.reloc == 's'
                                 : isfree || target.format == f_wasm;
    std::optional<CodeModel::Model> model;

    if (isfree && target.object == EM_RISCV)
        model = CodeModel::Medium;

    if (const char *code = machine.code)
        model = *code == 't'   ? CodeModel::Tiny
                : *code == 's' ? CodeModel::Small
                : *code == 'k' ? CodeModel::Kernel
                : *code == 'm' ? CodeModel::Medium
                               : CodeModel::Large;

    std::unique_ptr<TargetMachine> tm (cpu.target->createTargetMachine (
        cpu.triple, cpu.name, cpu.features, how,
        isfixed ? Reloc::Static : Reloc::PIC_, model,
        options.level >= l_max   ? CodeGenOptLevel::Aggressive
        : options.level == l_min ? CodeGenOptLevel::Default
                                 : CodeGenOptLevel::None));

    return tm;
}

void
setattributes (Module &m)
{
    for (Function &f : m)
    {
        if (f.isDeclaration ())
            continue;

        f.addFnAttr ("target-cpu", cpu.name);
        f.addFnAttr ("no-trapping-math", "true");
        f.addFnAttr ("min-legal-vector-width", "0");

        if (machine.tune)
            f.addFnAttr ("tune-cpu", machine.tune);

        /* Those that a function asks for come last, so they count.  */
        std::string own
            = f.getFnAttribute ("target-features").getValueAsString ().str ();

        if (!cpu.features.empty ())
            f.addFnAttr ("target-features",
                         cpu.features + (own.empty () ? "" : ",") + own);

        if (options.level == l_min
            && !f.hasFnAttribute (Attribute::OptimizeNone))
        {
            f.addFnAttr (Attribute::OptimizeForSize);
            f.addFnAttr (Attribute::MinSize);
        }

        if (options.isdebug && options.level <= l_dev)
            f.addFnAttr ("frame-pointer", "all");
    }
}

/* Return whether A and B are the same name.  A name of LEM has no `.` or `-`,
   so `sse4_2` is `sse4.2`.  */
static bool
issame (StringRef a, StringRef b)
{
    auto plain = [] (char c)
    {
        return c == '.' || c == '-' ? '_' : c;
    };

    return a.size () == b.size ()
           && std::equal (a.begin (), a.end (), b.begin (), [&] (char x, char y)
                          { return plain (x) == plain (y); });
}

extern "C" int
lem_has (const char *name)
{
    auto tm = newmachine ();
    const MCSubtargetInfo &info = tm->getMCSubtargetInfo ();

    for (const SubtargetFeatureKV &x : info.getAllProcessorFeatures ())
        if (issame (x.key (), name))
            return info.hasFeature (x.Value);

    return -1;
}

extern "C" void
lem_list (bool iscpus)
{
    auto tm = newmachine ();
    const MCSubtargetInfo &info = tm->getMCSubtargetInfo ();

    if (iscpus)
        for (const SubtargetSubTypeKV &x : info.getAllProcessorDescriptions ())
            outs () << x.key () << "\n";
    else
        for (const SubtargetFeatureKV &x : info.getAllProcessorFeatures ())
            outs () << left_justify (x.key (), 32)
                    << (info.hasFeature (x.Value) ? " * " : "   ") << x.desc ()
                    << "\n";

    outs ().flush ();
}
