/* cask.c - The file cask.lem.

   Part of the LEM project, under the MIT License.
   SPDX-License-Identifier: MIT

   Each line is `key = value`, `[section]`, or `# a comment`.  A value is the
   rest of its line, without quotes, and a list is words.  There is nothing else
   to know, so this reads it in one pass.  */

#include "tool/tool.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

const char *const levels[] = { "none", "min", "size", "fast", "max" };

int
oneof (const char *text, const char *const *names, int n)
{
    for (int i = 0; i < n; i++)
        if (!strcmp (text, names[i]))
            return i;

    return -1;
}

/* Return the text from FROM to TO without the spaces around it.  */
static char *
trimmed (const char *from, const char *to)
{
    while (from < to && (*from == ' ' || *from == '\t'))
        from++;

    while (from < to && strchr (" \t\r", to[-1]))
        to--;

    return print ("%.*s", (int)(to - from), from);
}

/* Take the first word of TEXT, and move it behind it.  Return NULL if there is
   none.  */
static char *
word (char **text)
{
    char *at = *text + strspn (*text, " \t");
    size_t n = strcspn (at, " \t");

    if (!n)
        return NULL;

    *text = at + n;

    if (*at && **text)
        *(*text)++ = 0;

    return at;
}

/* Return whether VALUE is yes or no.  */
static bool
isyes (const char *value, uint32_t pos)
{
    int i = oneof (value, (const char *const[]){ "no", "yes" }, 2);

    if (i < 0)
        fail (pos, "write `yes` or `no`");

    return i;
}

/* Set what KEY means for a cask.  */
static void
setkey (cask_t *p, const char *key, char *value, uint32_t pos)
{
    static const char *const keys[]
        = { "name",   "version", "profile", "link",
            "enable", "disable", "forbid",  "target" };
    int which = oneof (key, keys, 8);

    switch (which)
    {
    case 0:
        p->name = value;

        if (value[strspn (value, "abcdefghijklmnopqrstuvwxyz0123456789_")]
            || !*value || (*value >= '0' && *value <= '9'))
            fail (pos, "a name has small letters, digits and _");
        break;

    case 1:
        p->version = value;
        break;

    case 2:
        p->level = oneof (value, levels, l_max + 1);

        if (p->level < 0)
            fail (pos, "there is no profile `%s`", value);
        break;

    case 3:
        for (char *x; (x = word (&value));)
            push (&p->libraries, symof (x));
        break;

    case 4:
    case 5:
    case 6:
        for (char *x; (x = word (&value));)
        {
            int i = oneof (x, featnames, numfeatures);
            uint32_t one = !strcmp (x, "unsafe") ? f_unsafe
                           : i < 0               ? 0
                                                 : bit (i);

            if (!one)
                fail (pos, "there is no feature `%s`", x);

            if (which == 4)
                p->feats.on |= one;
            else
                p->feats.on &= ~one;

            if (which == 6)
                p->feats.locked |= one;
        }

        if (p->feats.on & p->feats.locked)
            fail (pos, "a feature is enabled and forbidden");
        break;

    case 7:
        p->target = value;
        break;

    default:
        fail (pos,
              "there is no key `%s`; use name, version, profile, target, "
              "link, enable, disable or forbid",
              key);
    }
}

bool
setmachine (struct machine *x, const char *key, const char *value, uint32_t pos)
{
    const struct setting *s = settingfor (key);

    if (!s)
        return false;

    if (!isgood (s, value))
    {
        const char *text = print ("`%s` is one of: %s", key,
                                  s->choices ? s->choices : "any text");

        if (pos)
            fail (pos, "%s", text);

        die ("%s", text);
    }

    *(const char **)((char *)x + s->at) = value;

    return true;
}

/* Set what KEY means for a profile.  */
static void
setprofile (struct profile *x, const char *key, char *value, uint32_t pos)
{
    static const char *const ltos[] = { "none", "thin", "full" };

    if (setmachine (&x->machine, key, value, pos))
        return;

    if (!strcmp (key, "debug"))
        x->isdebug = isyes (value, pos);
    else if (!strcmp (key, "lto"))
    {
        int i = oneof (value, ltos, 3);

        if (i < 0)
            fail (pos, "write `none`, `thin` or `full`");

        x->lto = i;
    }
    else
        fail (pos,
              "a profile has no key `%s`; use lto, debug, or a setting "
              "such as cpu",
              key);
}

/* Set what KEY means for a target.  */
static void
setgoal (struct goal *x, const char *key, const char *value, uint32_t pos)
{
    if (setmachine (&x->machine, key, value, pos))
        return;

    if (!strcmp (key, "root"))
        x->root = value;
    else if (!strcmp (key, "run"))
        x->run = value;
    else
        fail (pos,
              "a target has no key `%s`; use root, run, or a setting such "
              "as cpu",
              key);
}

cask_t
readcask (const char *folder)
{
    char *path
        = strcmp (folder, ".") ? print ("%s/cask.lem", folder) : "cask.lem";
    uint32_t f = fileopen (path);
    cask_t p = { .folder = folder,
                 .version = "0.0.0",
                 .level = -1,
                 .feats = { f_default, 0 },
                 .profiles = { [l_size] = { .lto = lto_thin },
                               [l_fast] = { .lto = lto_thin },
                               [l_max] = { .lto = lto_full,
                                           .machine = { .cpu = "native" } } } };

    push (&probes, path);

    if (!f)
        die ("there is no %s; `lem init` makes one", path);

    const char *at = files.at[f].text, *start = at;
    struct profile *profile = NULL;
    bool isdepend = false, isgoal = false;

    while (*at)
    {
        const char *end = at + strcspn (at, "\n"),
                   *stop = memchr (at, '#', end - at);
        uint32_t pos = files.at[f].base + (at + strspn (at, " \t") - start);
        char *line = trimmed (at, stop ? stop : end);
        char *sign = strchr (line, '=');

        at = end + (*end != 0);

        if (!*line)
            continue;

        if (*line == '[')
        {
            char *close = strchr (line, ']');

            if (!close || close[1])
                fail (pos, "write a section as `[name]`");

            char *name = trimmed (line + 1, close);
            int level = oneof (name, levels, l_max + 1);

            isdepend = !strcmp (name, "depend");
            isgoal = !strncmp (name, "target ", 7);
            profile = level < 0 ? NULL : p.profiles + level;

            if (isgoal)
                push (&p.goals,
                      (struct goal){ .name = trimmed (name + 7, close) });
            else if (!isdepend && !profile)
                fail (pos,
                      "there is no section `%s`; use depend, `target NAME` "
                      "or the name of a profile",
                      name);

            continue;
        }

        if (!sign)
            fail (pos, "write `key = value`");

        char *key = trimmed (line, sign),
             *value = trimmed (sign + 1, line + strlen (line));

        if (!*value)
            fail (pos, "`%s` has no value", key);

        if (profile)
            setprofile (profile, key, value, pos);
        else if (isgoal)
            setgoal (&p.goals.at[p.goals.n - 1], key, value, pos);
        else if (isdepend)
        {
            char *from = word (&value), *want = word (&value);

            if (word (&value))
                fail (pos, "write a folder, or an address and a version");

            push (&p.depends, (struct depend){ key, from, want, pos });
        }
        else
            setkey (&p, key, value, pos);
    }

    if (!p.name)
        fail (files.at[f].base, "a cask needs a `name`");

    return p;
}

const char *
folderof (const struct depend *d, const char *folder, bool isnew)
{
    if (d->want)
        return fetch (d, isnew);

    return *d->from == '/' || !strcmp (folder, ".")
               ? d->from
               : print ("%s/%s", folder, d->from);
}

void
adddepends (const cask_t *p, bool isnew)
{
    static map_t known;
    static vec (const char *) folders;
    static int depth;

    if (++depth > 32)
        die ("casks need one another in a circle");

    for (uint32_t i = 0; i < p->depends.n; i++)
    {
        const struct depend *d = p->depends.at + i;

        /* One program has one of these, and `addcore` takes that.  */
        if (!strcmp (d->name, "core"))
            continue;

        const char *folder = folderof (d, p->folder, isnew);
        uint32_t *at = mapat (&known, symof (d->name));

        if (*at)
        {
            char a[4096], b[4096];

            if (!realpath (folder, a) || !realpath (folders.at[*at - 1], b)
                || strcmp (a, b))
                fail (d->pos, "two casks called `%s` are needed", d->name);

            continue;
        }

        push (&folders, folder);
        *at = folders.n;

        cask_t inner = readcask (folder);

        adddepends (&inner, isnew);
        rootadd (d->name, print ("%s/src", folder), inner.feats);
    }

    depth--;
}

void
printtree (const cask_t *p, int depth)
{
    printf ("%*s%s %s\n", depth * 2, "", p->name, p->version);

    if (depth > 32)
        die ("casks need one another in a circle");

    for (uint32_t i = 0; i < p->depends.n; i++)
    {
        if (!strcmp (p->depends.at[i].from, "none"))
            continue;

        cask_t inner
            = readcask (folderof (p->depends.at + i, p->folder, false));

        printtree (&inner, depth + 1);
    }
}

/* Write TEXT to PATH, unless there is such a file.  */
static void
writenew (const char *path, const char *text)
{
    if (!access (path, F_OK))
        die ("%s already exists", path);

    if (!writeall (path, text, strlen (text)))
        die ("cannot write %s", path);
}

void
newcask (const char *folder, const char *name, bool islibrary)
{
    if (!*name || name[strspn (name, "abcdefghijklmnopqrstuvwxyz0123456789_")]
        || (*name >= '0' && *name <= '9'))
        die ("the name of a cask has small letters, digits and _, and `%s` "
             "does not",
             name);

    makefolder (print ("%s/src", folder));
    writenew (print ("%s/cask.lem", folder),
              print ("name = %s\nversion = 0.1.0\n\n[depend]\n", name));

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
                  ? print ("// Measured with `lem bench`.\n\n"
                           "use core::mem::keep;\nuse %s::twice;\n\n"
                           "#[bench]\nfn doubles() {\n"
                           "    keep(twice(keep(21)));\n}\n",
                           name)
                  : "// Measured with `lem bench`.\n\n"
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

    if (access (print ("%s/.gitignore", folder), F_OK))
        writenew (print ("%s/.gitignore", folder),
                  "/" hidden "/\n/" outside "/\n");
}
