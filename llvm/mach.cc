/* mach.cc - The processor that programs are for, as LLVM knows it.

   Part of the Melo project, under the MIT License.
   SPDX-License-Identifier: MIT.  */

#include "llvm/MC/MCSubtargetInfo.h"
#include "llvm/MC/TargetRegistry.h"
#include "llvm/Support/CommandLine.h"
#include "llvm/TargetParser/Host.h"

#include "emit.h"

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

/* Give LLVM the options that somebody has for it.  */
static void
setllvm ()
{
    std::string text = llvmoptions ();
    SmallVector<StringRef> all;
    std::vector<std::string> words = { "melo" };
    std::vector<const char *> list;

    SplitString (text, all);

    for (StringRef x : all)
        words.push_back (x.str ());

    for (auto &x : words)
        list.push_back (x.c_str ());

    if (list.size () > 1
        && !cl::ParseCommandLineOptions (list.size (), list.data (), "",
                                         &errs ()))
        die ("LLVM does not know these options");
}

/* Find the processor.  */
static void
start ()
{
    std::string error;

    setllvm ();

    startpart ();

    cpu.triple = Triple (machine.triple ? machine.triple : target.triple);

    if (cpu.triple.getArch () != Triple (target.triple).getArch ())
        die ("the triple `%s` is not one for %s", machine.triple, target.arch);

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
    TargetOptions how;

    /* One thread does this, and the others wait for it.  */
    static const bool once = (start (), true);

    (void)once;

    /* So the linker can leave out what nobody calls.  */
    how.FunctionSections = how.DataSections = options.level > l_dev;

    how.MCOptions.ABIName = target.calls;

    /* A program gives the same numbers everywhere, and on some processors one
       instruction for a * b + c is slower than two.  */
    how.AllowFPOpFusion = says (machine.fuse, "yes") ? FPOpFusion::Standard
                                                     : FPOpFusion::Strict;

    if (machine.floats)
        how.FloatABIType
            = *machine.floats == 'h' ? FloatABI::Hard : FloatABI::Soft;

    how.EmitAddrsig = says (machine.icf, "safe");

    /* The libraries for C of today do not look at the older section.  */
    how.UseInitArray = true;

    /* Without a system, a program lies where the linker puts it.  */
    bool isfree = target.isbare;
    bool isfixed = machine.reloc ? *machine.reloc == 's'
                                 : isfree || target.format == f_wasm;
    std::optional<CodeModel::Model> model;

    if (isfree && target.object == em_riscv)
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

    if (tm->createDataLayout ().getPointerSize () != target.word)
        die ("addresses of `%s` have another size", cpu.triple.str ().c_str ());

    return tm;
}

void
aim (Module &m, TargetMachine &tm)
{
    const char *guard = machine.guard;
    bool isarm = target.object == em_aarch64;

    m.setTargetTriple (tm.getTargetTriple ());
    m.setDataLayout (tm.createDataLayout ());

    /* The linker makes the code of some, and only knows this.  */
    if (machine.code && tm.getCodeModel () != CodeModel::Small)
        m.setCodeModel (tm.getCodeModel ());

    if (*target.calls)
        m.addModuleFlag (Module::Error, "target-abi",
                         MDString::get (m.getContext (), target.calls));

    if (!guard || *guard == 'n')
        return;

    if (!isarm && !target.isx86)
        die ("%s has nothing for the setting `guard`", target.arch);

    if (*guard != 'r')
        m.addModuleFlag (
            Module::Min,
            isarm ? "branch-target-enforcement" : "cf-protection-branch", 1);

    if (*guard != 'b')
        m.addModuleFlag (Module::Min,
                         isarm ? "sign-return-address" : "cf-protection-return",
                         1);
}

/* Give F what the settings say of its code.  */
static void
setcode (Function &f)
{
    /* What interrupts a program without a system writes below its stack.  */
    if (machine.redzone ? *machine.redzone == 'n'
                        : target.isbare || says (machine.code, "kernel"))
        f.addFnAttr (Attribute::NoRedZone);

    if (const char *frame = machine.frame)
        f.addFnAttr ("frame-pointer", *frame == 'c' ? "non-leaf" : frame);
    else if (options.isdebug && options.level <= l_dev)
        f.addFnAttr ("frame-pointer", "all");

    if (const char *unwind = machine.unwind)
        f.setUWTableKind (*unwind == 's'   ? UWTableKind::Sync
                          : *unwind == 'a' ? UWTableKind::Async
                                           : UWTableKind::None);

    if (const char *canary = machine.canary; canary && *canary != 'n')
        f.addFnAttr (*canary == 'a' ? Attribute::StackProtectReq
                                    : Attribute::StackProtectStrong);

    if (machine.align)
        f.setAlignment (Align (atoi (machine.align)));

    if (machine.vector && *machine.vector != 'n')
        f.addFnAttr ("prefer-vector-width", machine.vector);

    if (const char *guard = machine.guard;
        guard && target.object == em_aarch64 && *guard != 'n')
    {
        if (*guard != 'r')
            f.addFnAttr ("branch-target-enforcement");

        if (*guard != 'b')
        {
            f.addFnAttr ("sign-return-address", "non-leaf");
            f.addFnAttr ("sign-return-address-key", "a_key");
        }
    }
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

        setcode (f);
    }
}

#ifndef MELO_SELF
/* Return whether A and B are the same name.  A name of Melo has no `.` or `-`,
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
melo_has (const char *name)
{
    auto tm = newmachine ();
    const MCSubtargetInfo &info = tm->getMCSubtargetInfo ();

    for (const SubtargetFeatureKV &x : info.getAllProcessorFeatures ())
        if (issame (x.key (), name))
            return info.hasFeature (x.Value);

    return -1;
}
#else
/* Take the processor X, and return what LLVM knows of it.  */
static std::unique_ptr<TargetMachine>
machineof (const cpu_t *x)
{
    target = x->target;
    machine = x->machine;

    return newmachine ();
}

/* Write a line for each feature that X can have: `+` if it has it, or `-`, and
   its name.  A name of Melo has no `.` or `-`, so `sse4_2` is `sse4.2`.  */
extern "C" void
melo_features (const cpu_t *x, char **out, size_t *size)
{
    auto tm = machineof (x);
    const MCSubtargetInfo &info = tm->getMCSubtargetInfo ();
    std::string all;

    for (const SubtargetFeatureKV &f : info.getAllProcessorFeatures ())
    {
        all += info.hasFeature (f.Value) ? '+' : '-';

        for (char c : StringRef (f.key ()))
            all += c == '.' || c == '-' ? '_' : c;

        all += '\n';
    }

    *size = all.size ();
    *out = (char *)malloc (*size + 1);
    memcpy (*out, all.data (), *size);
}
#endif

extern "C" void
melo_list (bool iscpus)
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

#ifdef MELO_SELF
/* Print the processors that there are for X, or what they can have.  */
extern "C" void
melo_cpus (const cpu_t *x, bool iscpus)
{
    machineof (x);
    melo_list (iscpus);
}
#endif
