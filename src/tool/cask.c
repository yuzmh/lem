/* cask.c - The file cask.melo.

   Part of the Melo project, under the MIT License.
   SPDX-License-Identifier: MIT

   Each line is `key = value`, `[section]`, or `# a comment`.  A value is the
   rest of its line, without quotes, and a list is words.  The first keys are
   about the cask itself, and a section is `[dep]`, or has the name of a profile
   or a target.  There is nothing else to know, so this reads it in one pass. */

#include "tool/tool.h"
#include <string.h>

int
oneof (const char *text, const char *const *names, int n)
{
    for (int i = 0; i < n && names[i]; i++)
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

const char *
unslashed (const char *path)
{
    size_t n = strlen (path);

    while (n > 1 && path[n - 1] == '/')
        n--;

    return print ("%.*s", (int)n, path);
}

bool
isname (const char *text)
{
    return *text && !(*text >= '0' && *text <= '9')
           && !text[strspn (text, "abcdefghijklmnopqrstuvwxyz0123456789_")];
}

const char *
joined (const char *folder, const char *path)
{
    while (!strncmp (path, "./", 2))
        path += 2;

    if (isabsolute (path) || !strcmp (folder, "."))
        return path;

    /* What a link leads to has another folder around it.  */
    while (!strncmp (path, "..", 2) && (!path[2] || path[2] == '/')
           && isrealfolder (folder))
    {
        const char *slash = strrchr (folder, '/');
        const char *last = slash ? slash + 1 : folder;

        if (!strcmp (last, "..") || slash == folder)
            break;

        folder = slash ? print ("%.*s", (int)(slash - folder), folder) : ".";
        path += path[2] ? 3 : 2;

        if (!slash)
            return *path ? path : ".";
    }

    return *path ? print ("%s/%s", folder, path) : folder;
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

/* The folders that a pattern of `casks` means.  */
struct members
{
    cask_t *p;
    bool isany;
};

/* Add the cask in the folder FOUND to the workspace of DATA.  */
static void
addmember (void *data, const char *found)
{
    struct members *x = data;
    cask_t *p = x->p;
    const char *folder = print ("%s", found);

    for (uint32_t k = 0; k < p->members.n; k++)
        if (!strcmp (p->members.at[k], folder))
            return;

    if (!exists (print ("%s/cask.melo", folder)))
        return;

    push (&p->members, folder);
    x->isany = true;
}

/* Add the casks in the folders that PATTERN means to the workspace P.  */
static void
addmembers (cask_t *p, const char *pattern, uint32_t pos)
{
    pattern = joined (p->folder, unslashed (pattern));

    struct members x = { p, strpbrk (pattern, "*?[") };

    matchfiles (pattern, addmember, &x);

    if (!x.isany)
        fail (pos, "there is no cask in `%s`", pattern);
}

/* Enable or forbid the features in VALUE, as KEY says.  */
static void
setfeats (cask_t *p, sym_t key, char *value, uint32_t pos)
{
    for (char *x; (x = word (&value));)
    {
        int i = oneof (x, featnames, numfeatures);
        uint32_t one = !strcmp (x, "unsafe") ? f_unsafe : i < 0 ? 0 : bit (i);

        if (!one)
            fail (pos, "there is no feature `%s`", x);

        if (key == name_enable)
            p->feats.on |= one;
        else
            p->feats.on &= ~one;

        if (key == name_forbid)
            p->feats.locked |= one;
    }

    if (p->feats.on & p->feats.locked)
        fail (pos, "a feature is enabled and forbidden");
}

/* Return the number of the profile NAME, or end.  */
static int
levelof (const char *name, uint32_t pos)
{
    int i = oneof (name, levels, l_max + 1);

    if (i < 0)
        fail (pos, "there is no profile `%s`; use raw, dev, min or max", name);

    return i;
}

/* The functions below set what KEY means in one section of P, and return
   whether there is such a key.  */

/* The profile or the target of the section.  */
static struct profile *profile;
static struct goal *goal;

static bool
setcask (cask_t *p, sym_t key, char *value, uint32_t pos)
{
    if (key == name_version)
        p->version = value;
    else if (key == name_target)
        p->target = value;
    else if (key == name_profile)
        p->level = levelof (value, pos);
    else if (key == name_enable || key == name_forbid)
        setfeats (p, key, value, pos);
    else if (key == name_late || key == name_link)
        for (char *x; (x = word (&value));)
            push (key == name_late ? &p->late : &p->libraries, symof (x));
    else if (key == name_casks)
    {
        if (p->work && p->work != p)
            fail (pos, "a cask of a workspace has no casks of its own");

        p->work = p;

        for (char *x; (x = word (&value));)
            addmembers (p, x, pos);
    }
    else if (key != name_name)
        return false;
    else if (!isname (value))
        fail (pos, "a name has small letters, digits and _");
    else
        p->name = symof (value);

    return true;
}

static bool
setdep (cask_t *p, sym_t key, char *value, uint32_t pos)
{
    char *from = word (&value), *want = word (&value);

    if (word (&value))
        fail (pos, "write a folder, `work`, or an address and a version");

    push (&p->depends, (struct depend){ key, symof (from), want, pos });

    return true;
}

static bool
setprofile (cask_t *p, sym_t key, char *value, uint32_t pos)
{
    (void)p;

    if (key == name_debug)
        profile->isdebug = isyes (value, pos);
    else if (key != name_lto)
        return setmachine (&profile->machine, textof (key), value, pos);
    else
    {
        int i = oneof (value, ltos, 3);

        if (i < 0)
            fail (pos, "write `none`, `thin` or `full`");

        profile->lto = i;
    }

    return true;
}

static bool
setgoal (cask_t *p, sym_t key, char *value, uint32_t pos)
{
    if (key == name_script || key == name_root)
        value = print ("%s", joined (p->folder, value));

    if (key == name_root)
        goal->root = value;
    else if (key == name_run)
        goal->run = value;
    else
        return setmachine (&goal->machine, textof (key), value, pos);

    return true;
}

/* What sets the keys of a section, and which ones there are.  */
struct section
{
    bool (*set) (cask_t *p, sym_t key, char *value, uint32_t pos);
    const char *keys;
};

/* Begin the section that LINE names, and return it.  */
static struct section
opensection (cask_t *p, char *line, uint32_t pos)
{
    size_t n = strlen (line);

    if (line[n - 1] != ']')
        fail (pos, "write a section as `[name]`");

    const char *name = trimmed (line + 1, line + n - 1);

    if (!strcmp (name, "dep"))
        return (struct section){ setdep, NULL };

    /* Only the name of a target has a slash.  */
    if (strchr (name, '/'))
    {
        push (&p->goals, (struct goal){ .name = name });
        goal = &p->goals.at[p->goals.n - 1];

        return (struct section){ setgoal,
                                 "root, run, or a setting such as cpu" };
    }

    int i = oneof (name, levels, l_max + 1);

    if (i < 0)
        fail (pos,
              "there is no section `%s`; use dep, a profile such as max, or a "
              "target such as linux/aarch64",
              name);

    profile = p->profiles + i;

    return (struct section){ setprofile,
                             "lto, debug, or a setting such as cpu" };
}

/* Return a cask in FOLDER that begins with what its workspace W says.  */
static cask_t *
begin (const char *folder, const cask_t *w)
{
    cask_t *p = take (sizeof *p);

    *p = (cask_t){
        .folder = folder, .version = "0.0.0", .level = -1, .feats.on = f_default
    };

    if (!w)
        return p;

    p->work = w;
    p->level = w->level;
    p->target = w->target;
    p->feats = w->feats;
    memcpy (p->profiles, w->profiles, sizeof p->profiles);

    for (uint32_t i = 0; i < w->goals.n; i++)
        push (&p->goals, w->goals.at[i]);

    return p;
}

const cask_t *
parsecask (const char *folder, const cask_t *w)
{
    const char *path = joined (folder, "cask.melo");
    uint32_t f = fileopen (path);

    push (&probes, path);

    if (!f)
        die ("there is no %s; `melo new .` makes one", path);

    cask_t *p = begin (folder, w);
    const char *at = files.at[f].text, *start = at;
    struct section section
        = { setcask, "name, version, link, profile, target, enable, forbid, "
                     "late or casks" };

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
            section = opensection (p, line, pos);
            continue;
        }

        if (!sign)
            fail (pos, "write `key = value`");

        sym_t key = symof (trimmed (line, sign));
        char *value = trimmed (sign + 1, line + strlen (line));

        if (!*value)
            fail (pos, "`%s` has no value", textof (key));

        if (!section.set (p, key, value, pos))
            fail (pos, "there is no key `%s` here; use %s", textof (key),
                  section.keys);
    }

    if (!p->name && p->work != p)
        fail (files.at[f].base, "a cask needs a `name`");

    if (!strcmp (p->version, "work"))
    {
        if (!p->work || p->work == p)
            fail (files.at[f].base, "there is no workspace with a `version`");

        p->version = p->work->version;
    }

    return p;
}
