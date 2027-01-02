/* view.cc - What the back end asks of the compiler in Melo.

   Part of the Melo project, under the MIT License.
   SPDX-License-Identifier: MIT.  */

#include "llvm/Support/FileSystem.h"

#include "llvm-c/BitWriter.h"
#include "llvm-c/Core.h"
#include "llvm-c/TargetMachine.h"
#include "llvm-c/Transforms/PassBuilder.h"

#include "emit.h"

static view shown;
const view *now = &shown;
target_t target;
machine_t machine;
options_t options;
row<const typeinfo_t> types;
row<const niche_t> niches;
row<const declinfo_t> decls;
row<const instinfo_t> insts;
row<const blob_t> blobs;
row<const asm_t> asms;
row<const table_t> tables;

/* The compiler says what there is before all else.  SIZES are those of its
   types, in the order of view.h, as a mistake there would be hard to find.  */
extern "C" bool
melo_start (const view *v, const uint32_t *sizes)
{
    static const uint32_t own[]
        = { sizeof (typeinfo_t), sizeof (niche_t),    sizeof (declinfo_t),
            sizeof (instinfo_t), sizeof (blob_t),     sizeof (asm_t),
            sizeof (table_t),    sizeof (local_t),    sizeof (place_t),
            sizeof (proj_t),     sizeof (constant_t), sizeof (block_t),
            sizeof (stmt_t),     sizeof (file_t),     sizeof (view) };

    shown = *v;
    target = v->cpu.target;
    machine = v->cpu.machine;
    options = v->options;
    types = v->types;
    niches = v->niches;
    decls = v->decls;
    insts = v->insts;
    blobs = v->blobs;
    asms = v->asms;
    tables = v->tables;

    return !memcmp (own, sizes, sizeof own);
}

extern "C" void
melo_free (char *bytes)
{
    free (bytes);
}

const char *
saved (StringRef text)
{
    static thread_local BumpPtrAllocator all;

    return StringSaver (all).save (text).data ();
}

const char *
attrarg (node_t a, uint32_t i)
{
    sym_t name = now->attrarg (now->world, a, i);

    return name ? textof (name) : nullptr;
}

const char *
attrtext (list_t attrs, uint32_t name)
{
    node_t a = attrof (attrs, name);

    return a ? attrarg (a, 0) : nullptr;
}

bool
haspointerat (type_t t, uint64_t at)
{
    const typeinfo_t *x = T (t);

    if (at >= x->size)
        return false;

    switch (x->kind)
    {
    case t_ref:
    case t_ptr:
        return !at || (at == target.word && T (x->of)->kind == t_dyn);

    case t_fn:
        return true;

    case t_refine:
        return haspointerat (x->of, at);

    case t_array:
        return haspointerat (x->of, at % T (x->of)->size);
    }

    each (f, x->fields)
    {
        uint32_t from = itemof (x->places, i_f);

        if (at >= from && haspointerat (f, at - from))
            return true;
    }

    return false;
}

#define mostlanes 128

uint32_t
lanesof (type_t t, type_t *of)
{
    uint64_t n = 1;

    while (T (t)->kind == t_array && n && n <= mostlanes)
    {
        n = T (t)->value > mostlanes ? 0 : n * T (t)->value;
        t = T (t)->of;
    }

    *of = t;

    return T (t)->kind >= t_bool && T (t)->kind <= t_float && T (t)->bits <= 64
                   && n <= mostlanes
               ? n
               : 0;
}

void
turn (type_t t, char *at)
{
    const typeinfo_t *x = layout (t);
    uint32_t size = 0;

    switch (x->kind)
    {
    case t_bool:
    case t_int:
    case t_float:
        size = x->size;
        break;

    case t_ref:
    case t_ptr:
        /* An address gets its bytes from the linker.  */
        if (isfat (t))
            turn (ty_usize, at + target.word);

        if (x->kind == t_ptr)
            turn (ty_usize, at);
        return;

    case t_fn:
        return;

    case t_refine:
        turn (x->of, at);
        return;

    case t_array:
        for (uint64_t i = 0; i < x->value; i++)
            turn (x->of, at + i * layout (x->of)->size);
        return;

    case t_enum:
    {
        uint64_t tag = 0, is;
        uint32_t v = 0;

        size = T (x->niche ? niches.at[x->niche].as : tagof (t))->size;
        memcpy (&tag, at + x->tagat, size);

        /* What no number stands for is the variant with its own field there. */
        while (v + 1 < countof (x->numbers)
               && !(tagfor (t, v, &is) && is == tag))
            v++;

        if (x->niche && !(tagfor (t, v, &is) && is == tag))
            v = niches.at[x->niche].big;

        turn (itemof (x->fields, v), at + itemof (x->places, v));

        /* The largest variant has its own field there.  */
        if (x->niche && v == niches.at[x->niche].big)
            return;

        at += x->tagat;
        break;
    }

    default:
        each (f, x->fields)
            turn (f, at + itemof (x->places, i_f));
        return;
    }

    for (uint32_t i = 0; i < size / 2; i++)
    {
        char one = at[i];

        at[i] = at[size - 1 - i];
        at[size - 1 - i] = one;
    }
}

bool
thisfolder (char *to, size_t size)
{
    SmallString<256> path;

    if (sys::fs::current_path (path) || path.size () >= size)
        return false;

    strcpy (to, path.c_str ());

    return true;
}

const char *
lastname (const char *name)
{
    const char *last = name;

    for (const char *c = name; *c && *c != '<' && *c != '('; c++)
        if (c[0] == ':' && c[1] == ':')
            last = c + 2;

    return last;
}

std::string
llvmoptions ()
{
    std::string all = machine.llvm ? machine.llvm : "";

    /* LLVM would round a * b + c once if it knows all three.  */
    if (!says (machine.fuse, "yes"))
        all += " -disable-fp-call-folding";

    if (says (machine.vector, "none"))
        all += " -vectorize-loops=false -vectorize-slp=false";

    return all;
}

const char *
print (const char *format, ...)
{
    char text[4096];
    va_list args;

    va_start (args, format);
    vsnprintf (text, sizeof text, format, args);
    va_end (args);

    return saved (text);
}

void
die (const char *format, ...)
{
    char text[4096];
    va_list args;

    va_start (args, format);
    vsnprintf (text, sizeof text, format, args);
    va_end (args);
    fprintf (stderr, "melo: %s\n", text);
    exit (1);
}

/* What the compiler calls of the API in C, as the library exports nothing of
   LLVM on every system.  The order is that of src/api.me.  */
extern "C" bool
melo_api (void **to, uint32_t n)
{
    void *const all[] = {
#define x(name) reinterpret_cast<void *> (&name)
        x (LLVMCreatePassBuilderOptions),
        x (LLVMPassBuilderOptionsSetLoopVectorization),
        x (LLVMPassBuilderOptionsSetSLPVectorization),
        x (LLVMPassBuilderOptionsSetLoopInterleaving),
        x (LLVMPassBuilderOptionsSetLoopUnrolling),
        x (LLVMPassBuilderOptionsSetMergeFunctions),
        x (LLVMRunPasses),
        x (LLVMDisposePassBuilderOptions),
        x (LLVMGetErrorMessage),
        x (LLVMTargetMachineEmitToMemoryBuffer),
        x (LLVMWriteBitcodeToMemoryBuffer),
        x (LLVMGetBufferStart),
        x (LLVMGetBufferSize),
        x (LLVMDisposeMemoryBuffer),
        x (LLVMPrintModuleToString),
        x (LLVMDisposeMessage),
        x (LLVMGetModuleContext),
        x (LLVMDisposeModule),
        x (LLVMContextDispose),
        x (LLVMDisposeTargetMachine),
#undef x
    };

    if (n != sizeof all / sizeof all[0])
        return false;

    memcpy (to, all, sizeof all);

    return true;
}
