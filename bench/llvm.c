/* llvm.c - Measures pipelines of LLVM.

   Part of the LEM project, under the MIT License.
   SPDX-License-Identifier: MIT

   Usage:

     llvm FUNCTIONS FORM PASSES LEVEL [OBJECT]

   FORM is "ssa" or "slots": whether loops keep their variables in phis or in
   memory that a pass has to promote.  PASSES is a pipeline as opt reads it, or
   "-" for none.  LEVEL is that of the generator of code, from 0 to 3.  */

#include <llvm-c/Analysis.h>
#include <llvm-c/Core.h>
#include <llvm-c/Error.h>
#include <llvm-c/Target.h>
#include <llvm-c/TargetMachine.h>
#include <llvm-c/Transforms/PassBuilder.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/resource.h>
#include <time.h>

/* Return the time in milliseconds.  */
static double
now (void)
{
    struct timespec t;

    clock_gettime (CLOCK_MONOTONIC, &t);

    return t.tv_sec * 1e3 + t.tv_nsec / 1e6;
}

/* Add function number I to M.  It sums an expression over an array, with a
   branch and a checked index in the loop, and calls the function before it.  */
static LLVMValueRef
build (LLVMModuleRef m, LLVMBuilderRef b, int i, LLVMValueRef before,
       bool isssa)
{
    LLVMContextRef c = LLVMGetModuleContext (m);
    LLVMTypeRef i32 = LLVMInt32TypeInContext (c);
    LLVMTypeRef i64 = LLVMInt64TypeInContext (c);
    LLVMTypeRef ptr = LLVMPointerTypeInContext (c, 0);
    LLVMTypeRef params[] = { ptr, i64, i32 };
    LLVMTypeRef type = LLVMFunctionType (i64, params, 3, 0);
    char name[32];

    snprintf (name, sizeof name, "f%d", i);

    LLVMValueRef f = LLVMAddFunction (m, name, type);
    LLVMValueRef data = LLVMGetParam (f, 0), n = LLVMGetParam (f, 1);
    LLVMValueRef key = LLVMGetParam (f, 2);
    LLVMValueRef zero = LLVMConstInt (i64, 0, 0),
                 one = LLVMConstInt (i64, 1, 0);
    LLVMBasicBlockRef blocks[7];

    for (int k = 0; k < 7; k++)
        blocks[k] = LLVMAppendBasicBlockInContext (c, f, "");

    LLVMBasicBlockRef entry = blocks[0], head = blocks[1], body = blocks[2];
    LLVMBasicBlockRef odd = blocks[3], next = blocks[4], end = blocks[5];
    LLVMBasicBlockRef trap = blocks[6];
    LLVMValueRef slots[4], at, sum, args[3] = { data, n, key };

    LLVMPositionBuilderAtEnd (b, entry);

    if (!isssa)
    {
        for (int k = 0; k < 4; k++)
            slots[k] = LLVMBuildAlloca (b, i64, "");

        LLVMBuildStore (b, zero, slots[0]);
        LLVMBuildStore (b, zero, slots[1]);
    }

    LLVMBuildBr (b, head);
    LLVMPositionBuilderAtEnd (b, head);

    if (isssa)
    {
        at = LLVMBuildPhi (b, i64, "");
        sum = LLVMBuildPhi (b, i64, "");
    }
    else
        at = LLVMBuildLoad2 (b, i64, slots[0], "");

    LLVMBuildCondBr (b, LLVMBuildICmp (b, LLVMIntULT, at, n, ""), body, end);
    LLVMPositionBuilderAtEnd (b, body);

    if (!isssa)
        at = LLVMBuildLoad2 (b, i64, slots[0], "");

    LLVMValueRef x = LLVMBuildLoad2 (
        b, i32, LLVMBuildInBoundsGEP2 (b, i32, data, &at, 1, ""), "");
    LLVMValueRef y = LLVMBuildMul (b, x, LLVMConstInt (i32, 2 * i + 3, 0), "");

    y = LLVMBuildXor (b, y, key, "");
    LLVMValueRef wide = LLVMBuildZExt (b, y, i64, "");

    if (!isssa)
        LLVMBuildStore (b, wide, slots[2]);

    LLVMValueRef bit = LLVMBuildAnd (b, y, LLVMConstInt (i32, 1, 0), "");

    LLVMBuildCondBr (
        b, LLVMBuildICmp (b, LLVMIntNE, bit, LLVMConstInt (i32, 0, 0), ""), odd,
        next);
    LLVMPositionBuilderAtEnd (b, odd);

    LLVMValueRef more = isssa ? wide : LLVMBuildLoad2 (b, i64, slots[2], "");

    more = LLVMBuildAdd (b, more, LLVMConstInt (i64, i + 7, 0), "");

    if (!isssa)
        LLVMBuildStore (b, more, slots[2]);

    LLVMBuildBr (b, next);
    LLVMPositionBuilderAtEnd (b, next);

    LLVMValueRef value;

    if (isssa)
    {
        LLVMValueRef in[] = { wide, more };
        LLVMBasicBlockRef from[] = { body, odd };

        value = LLVMBuildPhi (b, i64, "");
        LLVMAddIncoming (value, in, from, 2);
    }
    else
    {
        value = LLVMBuildLoad2 (b, i64, slots[2], "");
        sum = LLVMBuildLoad2 (b, i64, slots[1], "");
        at = LLVMBuildLoad2 (b, i64, slots[0], "");
    }

    LLVMValueRef total = LLVMBuildAdd (b, sum, value, "");
    LLVMValueRef after = LLVMBuildAdd (b, at, one, "");

    if (isssa)
    {
        LLVMValueRef ats[] = { zero, after }, sums[] = { zero, total };
        LLVMBasicBlockRef from[] = { entry, next };

        LLVMAddIncoming (at, ats, from, 2);
        LLVMAddIncoming (sum, sums, from, 2);
    }
    else
    {
        LLVMBuildStore (b, total, slots[1]);
        LLVMBuildStore (b, after, slots[0]);
    }

    LLVMBuildBr (b, head);
    LLVMPositionBuilderAtEnd (b, end);

    if (!isssa)
        sum = LLVMBuildLoad2 (b, i64, slots[1], "");

    /* A check as LEM makes them, and a call.  */
    LLVMBasicBlockRef good = LLVMAppendBasicBlockInContext (c, f, "");

    LLVMBuildCondBr (
        b, LLVMBuildICmp (b, LLVMIntEQ, sum, LLVMConstInt (i64, -1, 0), ""),
        trap, good);
    LLVMPositionBuilderAtEnd (b, trap);
    LLVMTypeRef none = LLVMFunctionType (LLVMVoidTypeInContext (c), NULL, 0, 0);
    LLVMValueRef stop = LLVMGetNamedFunction (m, "llvm.trap");

    if (!stop)
        stop = LLVMAddFunction (m, "llvm.trap", none);

    LLVMBuildCall2 (b, none, stop, NULL, 0, "");
    LLVMBuildUnreachable (b);
    LLVMPositionBuilderAtEnd (b, good);

    if (before && i % 8)
        sum = LLVMBuildAdd (b, sum,
                            LLVMBuildCall2 (b, type, before, args, 3, ""), "");

    LLVMBuildRet (b, sum);

    return f;
}

int
main (int argc, char **argv)
{
    if (argc < 5)
        return 2;

    int count = atoi (argv[1]);
    double start = now ();

    LLVMInitializeX86TargetInfo ();
    LLVMInitializeX86Target ();
    LLVMInitializeX86TargetMC ();
    LLVMInitializeX86AsmPrinter ();

    char *triple = LLVMGetDefaultTargetTriple (), *error = NULL;
    LLVMTargetRef target;

    if (LLVMGetTargetFromTriple (triple, &target, &error))
        return puts (error), 1;

    LLVMTargetMachineRef tm = LLVMCreateTargetMachine (
        target, triple, "x86-64-v3", "", atoi (argv[4]), LLVMRelocPIC,
        LLVMCodeModelDefault);
    LLVMContextRef c = LLVMContextCreate ();
    LLVMModuleRef m = LLVMModuleCreateWithNameInContext ("bench", c);
    LLVMBuilderRef b = LLVMCreateBuilderInContext (c);

    LLVMSetTarget (m, triple);
    LLVMSetModuleDataLayout (m, LLVMCreateTargetDataLayout (tm));

    double ready = now ();
    LLVMValueRef f = NULL;

    for (int i = 0; i < count; i++)
        f = build (m, b, i, f, !strcmp (argv[2], "ssa"));

    double built = now ();

    if (strcmp (argv[3], "-"))
    {
        LLVMPassBuilderOptionsRef options = LLVMCreatePassBuilderOptions ();
        LLVMErrorRef bad = LLVMRunPasses (m, argv[3], tm, options);

        if (bad)
            return puts (LLVMGetErrorMessage (bad)), 1;
    }

    double optimized = now ();
    LLVMMemoryBufferRef object;

    if (LLVMTargetMachineEmitToMemoryBuffer (tm, m, LLVMObjectFile, &error,
                                             &object))
        return puts (error), 1;

    double done = now ();
    struct rusage use;
    unsigned major, minor, patch;

    getrusage (RUSAGE_SELF, &use);
    LLVMGetVersion (&major, &minor, &patch);

    if (argc > 5)
    {
        FILE *file = fopen (argv[5], "w");

        fwrite (LLVMGetBufferStart (object), LLVMGetBufferSize (object), 1,
                file);
        fclose (file);
    }

    printf ("%u %.2f %.2f %.2f %.2f %ld %zu\n", major, ready - start,
            built - ready, optimized - built, done - optimized,
            use.ru_maxrss / 1024, LLVMGetBufferSize (object));

    return 0;
}
