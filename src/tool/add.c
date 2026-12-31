/* add.c - `melo add`, which writes a dependency to cask.melo.

   Part of the Melo project, under the MIT License.
   SPDX-License-Identifier: MIT.  */

#include "tool/tool.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Return the full path of the folder PATH, or end.  */
static const char *
wholepath (const char *path)
{
    char full[4096];

    if (!fullpath (path, full, sizeof full))
        die ("there is no folder %s", path);

    return print ("%s", full);
}

/* Return the folder TO as seen from FROM.  Both are full paths.  */
static const char *
between (const char *from, const char *to)
{
    size_t same = 0, i = 0;

    for (; from[i] && from[i] == to[i]; i++)
        if (from[i] == '/')
            same = i;

    /* One of them can be a part of the other.  */
    if ((!from[i] || from[i] == '/') && (!to[i] || to[i] == '/'))
        same = i;

    /* Nothing leads from one drive of Windows to another.  */
    if (*from != *to)
        return to;

    const char *up = "", *rest = to + same + (to[same] == '/');

    for (const char *at = from + same; *at; at++)
        if (*at == '/')
            up = print ("%s%s..", up, *up ? "/" : "");

    return !*rest ? *up ? up : "." : print ("%s%s%s", up, *up ? "/" : "", rest);
}

/* Return the last part of the address FROM, without a `.git`.  */
static const char *
lastof (const char *from)
{
    const char *path = unslashed (from), *slash = strrchr (path, '/');
    const char *name = slash ? slash + 1 : path;
    size_t n = strlen (name);

    return n > 4 && !strcmp (name + n - 4, ".git")
               ? print ("%.*s", (int)n - 4, name)
               : name;
}

/* Return TEXT with LINE at the end of its section [dep], or with a new one. */
static const char *
withline (const char *text, const char *line)
{
    const char *end = NULL;
    bool isin = false;

    for (const char *at = text; *at;)
    {
        size_t n = strcspn (at, "\n");
        const char *first = at + strspn (at, " \t\r");

        if (*first == '[')
            isin = !strncmp (first, "[dep]", 5);

        at += n + (at[n] == '\n');

        /* Empty lines stay behind it.  */
        if (isin && *first != '\n' && *first)
            end = at;
    }

    if (!end)
    {
        line = print ("\n[dep]\n%s", line);
        end = text + strlen (text);
    }

    return print ("%.*s%s%s\n%s", (int)(end - text), text,
                  end > text && end[-1] != '\n' ? "\n" : "", line, end);
}

void
adddep (const cask_t *p)
{
    const char *path = joined (p->folder, "cask.melo");
    struct depend d = { .name = args.name ? symof (args.name) : 0,
                        .from = symof (args.file) };

    /* A name alone is a cask of the workspace.  */
    if (p->work && isname (args.file) && caskof (p->work, d.from))
    {
        d.name = d.name ? d.name : d.from;
        d.from = name_work;
    }
    else if (args.version
             || (strchr (args.file, ':') && !isabsolute (args.file)))
    {
        d.name = d.name ? d.name : symof (lastof (args.file));
        d.want = args.version ? args.version : "HEAD";
    }
    else
    {
        d.from = symof (
            between (wholepath (p->folder), wholepath (fromuser (args.file))));

        if (!d.name)
            d.name = readcask (joined (p->folder, textof (d.from)))->name;
    }

    if (!d.name || !isname (textof (d.name)))
        die ("`%s` cannot be the name of a cask; `-n` gives another one",
             d.name ? textof (d.name) : args.file);

    for (uint32_t i = 0; i < p->depends.n; i++)
        if (p->depends.at[i].name == d.name)
            die ("%s has a `%s` already", path, textof (d.name));

    if (strpbrk (textof (d.from), " \t#"))
        die ("%s cannot have the path `%s`", path, textof (d.from));

    /* It has to be there before anything is written.  */
    openlock ();

    const cask_t *new = readcask (folderof (&d, p->folder, false));

    if (new == p)
        die ("a cask cannot need itself");

    size_t size;
    const char *text = readall (path, &size);
    const char *line = print ("%s = %s%s%s", textof (d.name), textof (d.from),
                              d.want ? " " : "", d.want ? d.want : "");

    text = withline (text ? text : "", line);

    if (!writeall (path, text, strlen (text)))
        die ("cannot write %s", path);

    closelock (false);

    if (!options.isquiet)
        printf ("%s: %s\n", path, line);
}
