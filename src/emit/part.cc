/* part.cc - The part of LLVM that makes code for the target.

   Part of the Melo project, under the MIT License.
   SPDX-License-Identifier: MIT

   LLVM has a part for each kind of processor, and each part has functions that
   make it known.  The table has those of the LLVM that this is built with, from
   its own lists, so the compiler checks that all of them are there.  */

#include "llvm/Support/TargetSelect.h"

#include "emit/emit.h"

static const struct
{
    StringRef part;
    void (*start) ();
} starts[] = {

#define LLVM_TARGET(name)                                                      \
    { #name, LLVMInitialize##name##TargetInfo },                               \
        { #name, LLVMInitialize##name##Target },                               \
        { #name, LLVMInitialize##name##TargetMC },
#include "llvm/Config/Targets.def"
#define LLVM_ASM_PRINTER(name) { #name, LLVMInitialize##name##AsmPrinter },
#include "llvm/Config/AsmPrinters.def"
#define LLVM_ASM_PARSER(name) { #name, LLVMInitialize##name##AsmParser },
#include "llvm/Config/AsmParsers.def"
};

void
startpart ()
{
    for (auto &x : starts)
        if (x.part == target.part)
            x.start ();
}
