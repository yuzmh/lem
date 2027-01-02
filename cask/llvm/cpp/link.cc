/* link.cc - LLD, and archives.

   Part of the Melo project, under the MIT License.
   SPDX-License-Identifier: MIT.  */

#include "lld/Common/CommonLinkerContext.h"
#include "lld/Common/Driver.h"
#include "llvm/Object/ArchiveWriter.h"

#include "emit.h"

LLD_HAS_DRIVER (elf)
LLD_HAS_DRIVER (mingw)
LLD_HAS_DRIVER (macho)
LLD_HAS_DRIVER (wasm)

extern "C" bool
melo_link (const char *const *args, size_t n)
{
    /* LLD itself would choose by the system that it runs on.  */
    auto *link = target.format == f_elf     ? &lld::elf::link
                 : target.format == f_coff  ? &lld::mingw::link
                 : target.format == f_macho ? &lld::macho::link
                                            : &lld::wasm::link;
    std::vector<const char *> all (args, args + n);

#ifdef _WIN32
    /* Threads of LLD wait for the end of the program, and Windows has ended
       them before the library hears of it: then it waits for ever.  */
    all.push_back ("--threads=1");
#endif

    bool good = link (all, outs (), errs (), false, false);

    lld::CommonLinkerContext::destroy ();

    return good;
}

extern "C" bool
melo_pack (const char *path, const char *const *paths, size_t n)
{
    std::vector<NewArchiveMember> members;

    for (size_t i = 0; i < n; i++)
    {
        auto x = NewArchiveMember::getFile (paths[i], true);

        if (!x)
            die ("cannot read %s", paths[i]);

        members.push_back (std::move (*x));
        members.back ().MemberName
            = members.back ().Buf->getBufferIdentifier ();
    }

    Error e = writeArchive (path, members, SymtabWritingMode::NormalSymtab,
                            target.format == f_macho ? object::Archive::K_DARWIN
                                                     : object::Archive::K_GNU,
                            true, false);

    if (!e)
        return true;

    errs () << toString (std::move (e)) << "\n";

    return false;
}
