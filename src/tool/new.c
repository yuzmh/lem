/* new.c - Makes the files of new casks and workspaces.

   Part of the LEM project, under the MIT License.
   SPDX-License-Identifier: MIT.  */

#include "tool/tool.h"
#include <string.h>
#include <unistd.h>

/* Write TEXT to PATH, unless there is such a file.  */
static void
writenew (const char *path, const char *text)
{
    if (!access (path, F_OK))
        die ("%s already exists", path);

    if (!writeall (path, text, strlen (text)))
        die ("cannot write %s", path);
}

/* Leave out what `lem` writes to FOLDER, unless there is a .gitignore.  */
static void
writeignore (const char *folder)
{
    const char *path = print ("%s/.gitignore", folder);

    if (access (path, F_OK))
        writenew (path, "/" hidden "/\n/" outside "/\n");
}

void
newcask (const char *folder, const char *name, bool islibrary, bool ismember)
{
    if (!isname (name))
        die ("the name of a cask has small letters, digits and _, and `%s` "
             "does not",
             name);

    makefolder (print ("%s/src", folder));
    writenew (print ("%s/cask.lem", folder),
              print ("[cask]\nname = %s\nversion = 0.1.0\n\n[dep]\n", name));

    if (islibrary)
        writenew (
            print ("%s/src/lib.em", folder),
            "// What other casks can use.\n\n"
            "pub fn twice(x: u32) -> u32 {\n    x * 2\n}\n\n"
            "#[test]\nfn doubles() {\n    assert!(twice(21) == 42);\n}\n");
    else
        writenew (print ("%s/src/main.em", folder),
                  "fn main() {\n    println!(\"Hello from LEM\");\n}\n");

    makefolder (print ("%s/bench", folder));
    writenew (print ("%s/bench/all.em", folder),
              islibrary
                  ? print ("// Measured with `lem test -b`.\n\n"
                           "use core::mem::keep;\nuse %s::twice;\n\n"
                           "#[bench]\nfn doubles() {\n"
                           "    keep(twice(keep(21)));\n}\n",
                           name)
                  : "// Measured with `lem test -b`.\n\n"
                    "use core::mem::keep;\n\n#[bench]\nfn sums() {\n"
                    "    let mut sum = 0u64;\n\n"
                    "    for i in 0..keep(1000u64) {\n        sum += i * i;\n"
                    "    }\n\n    keep(sum);\n}\n");
    makefolder (print ("%s/test", folder));
    writenew (print ("%s/test/all.em", folder),
              islibrary
                  ? print ("// Tests that only see what is public.\n\n"
                           "use %s::twice;\n\n#[test]\nfn doubles() {\n"
                           "    assert!(twice(4) == 8);\n}\n",
                           name)
                  : "// Tests that only see what is public.\n\n"
                    "#[test]\nfn works() {\n    assert!(1 + 1 == 2);\n}\n");

    /* A workspace has the folders that this leaves out.  */
    if (!ismember)
        writeignore (folder);
}

void
newwork (const char *folder)
{
    makefolder (folder);
    writenew (print ("%s/cask.lem", folder),
              "# The casks that share this folder.\n"
              "[work]\ncasks = *\nversion = 0.1.0\n\n[dep]\n");
    writeignore (folder);
}
