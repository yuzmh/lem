/* link.cc - LLD, and archives.

   Part of the LEM project, under the MIT License.
   SPDX-License-Identifier: MIT.  */

#include "lld/Common/Driver.h"
#include "llvm/Object/ArchiveWriter.h"

#include "emit/emit.h"

LLD_HAS_DRIVER (elf)
LLD_HAS_DRIVER (mingw)
LLD_HAS_DRIVER (macho)
LLD_HAS_DRIVER (wasm)

extern "C" bool
lem_link (const char *const *args, size_t n)
{
    lld::Result r
        = lld::lldMain (ArrayRef<const char *> (args, n), outs (), errs (),
                        { { lld::Gnu, &lld::elf::link },
                          { lld::MinGW, &lld::mingw::link },
                          { lld::Darwin, &lld::macho::link },
                          { lld::Wasm, &lld::wasm::link } });

    return !r.retCode;
}

extern "C" bool
lem_pack (const char *path, const char *const *paths, size_t n)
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
