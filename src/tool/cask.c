/* cask.c - The file cask.lem.

   Part of the LEM project, under the MIT License.
   SPDX-License-Identifier: MIT

   Each line is `[section]`, `key = value`, or `# a comment`.  A value is the
   rest of its line, without quotes, and a list is words.  There is nothing else
   to know, so this reads it in one pass.  */

#include "tool/tool.h"
#include <glob.h>
#include <string.h>
#include <sys/stat.h>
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

bool
isname (const char *text)
{
    return *text && !(*text >= '0' && *text <= '9')
           && !text[strspn (text, "abcdefghijklmnopqrstuvwxyz0123456789_")];
}

const char *
joined (const char *folder, const char *path)
{
    struct stat info;

    while (!strncmp (path, "./", 2))
        path += 2;

    if (*path == '/' || !strcmp (folder, "."))
        return path;

    /* What a link leads to has another folder around it.  */
    while (!strncmp (path, "..", 2) && (!path[2] || path[2] == '/')
           && !lstat (folder, &info) && S_ISDIR (info.st_mode))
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

/* A key that a section does not have.  */
static _Noreturn void
nokey (const char *section, const char *key, const char *keys, uint32_t pos)
{
    fail (pos, "[%s] has no key `%s`; use %s", section, key, keys);
}

/* The functions below set what KEY means in one section of P.  LEVEL is the
   profile of the section, if it has one.  */

static void
setcask (cask_t *p, int level, const char *key, char *value, uint32_t pos)
{
    (void)level;

    if (!strcmp (key, "version"))
        p->version = value;
    else if (strcmp (key, "name"))
        nokey ("cask", key, "name or version", pos);
    else if (!isname (value))
        fail (pos, "a name has small letters, digits and _");
    else
        p->name = value;
}

/* Add the casks in the folders that PATTERN means to the workspace P.  */
static void
addmembers (cask_t *p, const char *pattern, uint32_t pos)
{
    glob_t found = { 0 };
    size_t n = strlen (pattern);

    /* `app/` is the same as `app`.  */
    while (n > 1 && pattern[n - 1] == '/')
        n--;

    pattern = joined (p->folder, print ("%.*s", (int)n, pattern));
    glob (pattern, 0, NULL, &found);

    bool isany = strpbrk (pattern, "*?[");

    for (size_t i = 0; i < found.gl_pathc; i++)
    {
        const char *folder = print ("%s", found.gl_pathv[i]);
        bool isknown = false;

        for (uint32_t k = 0; k < p->members.n; k++)
            isknown |= !strcmp (p->members.at[k], folder);

        if (!isknown && !access (print ("%s/cask.lem", folder), F_OK))
        {
            push (&p->members, folder);
            isany = true;
        }
    }

    globfree (&found);

    if (!isany)
        fail (pos, "there is no cask in `%s`", pattern);
}

static void
setwork (cask_t *p, int level, const char *key, char *value, uint32_t pos)
{
    (void)level;

    if (!strcmp (key, "version"))
        p->common = value;
    else if (strcmp (key, "casks"))
        nokey ("work", key, "casks or version", pos);
    else
        for (char *x; (x = word (&value));)
            addmembers (p, x, pos);
}

static void
setbuild (cask_t *p, int level, const char *key, char *value, uint32_t pos)
{
    (void)level;

    if (!strcmp (key, "target"))
        p->target = value;
    else if (!strcmp (key, "link"))
        for (char *x; (x = word (&value));)
            push (&p->libraries, symof (x));
    else if (strcmp (key, "profile"))
        nokey ("build", key, "profile, target or link", pos);
    else if ((p->level = oneof (value, levels, l_max + 1)) < 0)
        fail (pos, "there is no profile `%s`", value);
}

static void
setfeat (cask_t *p, int level, const char *key, char *value, uint32_t pos)
{
    static const char *const keys[] = { "enable", "disable", "forbid" };
    int which = oneof (key, keys, 3);

    (void)level;

    if (which < 0)
        nokey ("feat", key, "enable, disable or forbid", pos);

    for (char *x; (x = word (&value));)
    {
        int i = oneof (x, featnames, numfeatures);
        uint32_t one = !strcmp (x, "unsafe") ? f_unsafe : i < 0 ? 0 : bit (i);

        if (!one)
            fail (pos, "there is no feature `%s`", x);

        if (which == 0)
            p->feats.on |= one;
        else
            p->feats.on &= ~one;

        if (which == 2)
            p->feats.locked |= one;
    }

    if (p->feats.on & p->feats.locked)
        fail (pos, "a feature is enabled and forbidden");
}

static void
setdep (cask_t *p, int level, const char *key, char *value, uint32_t pos)
{
    char *from = word (&value), *want = word (&value);

    (void)level;

    if (word (&value))
        fail (pos, "write a folder, `work`, or an address and a version");

    push (&p->depends, (struct depend){ key, from, want, pos });
}

static void
setprofile (cask_t *p, int level, const char *key, char *value, uint32_t pos)
{
    static const char *const ltos[] = { "none", "thin", "full" };
    struct profile *x = p->profiles + level;

    if (setmachine (&x->machine, key, value, pos))
        return;

    if (!strcmp (key, "debug"))
        x->isdebug = isyes (value, pos);
    else if (strcmp (key, "lto"))
        nokey (print ("profile %s", levels[level]), key,
               "lto, debug, or a setting such as cpu", pos);
    else
    {
        int i = oneof (value, ltos, 3);

        if (i < 0)
            fail (pos, "write `none`, `thin` or `full`");

        x->lto = i;
    }
}

static void
setgoal (cask_t *p, int level, const char *key, char *value, uint32_t pos)
{
    struct goal *x = &p->goals.at[p->goals.n - 1];

    (void)level;

    if (setmachine (&x->machine, key, value, pos))
        return;

    if (!strcmp (key, "root"))
        x->root = value;
    else if (!strcmp (key, "run"))
        x->run = value;
    else
        nokey (print ("target %s", x->name), key,
               "root, run, or a setting such as cpu", pos);
}

/* The sections.  Those with a name of their own have it behind a space.  */
static const struct section
{
    const char *name;
    bool isnamed;
    void (*set) (cask_t *p, int level, const char *key, char *value,
                 uint32_t pos);
} sections[] = {
    { "cask", false, setcask },   { "work", false, setwork },
    { "build", false, setbuild }, { "feat", false, setfeat },
    { "dep", false, setdep },     { "profile", true, setprofile },
    { "target", true, setgoal },  { 0 },
};

/* Begin the section that LINE names, and return it.  Its profile goes to
   LEVEL.  */
static const struct section *
opensection (cask_t *p, char *line, int *level, uint32_t pos)
{
    char *close = strchr (line, ']');

    if (!close || close[1])
        fail (pos, "write a section as `[name]`");

    char *rest = trimmed (line + 1, close), *name = word (&rest);
    char *own = word (&rest);
    const struct section *s = sections;

    while (s->name && (!name || strcmp (s->name, name)))
        s++;

    if (!s->name)
        fail (pos,
              "there is no section `%s`; use cask, work, build, feat, dep, "
              "`profile NAME` or `target NAME`",
              name ? name : "");

    if (s->isnamed != (own != NULL) || word (&rest))
        fail (pos, "write this section as `[%s%s]`", s->name,
              s->isnamed ? " NAME" : "");

    if (s->set == setwork)
    {
        if (p->work)
            fail (pos, "a cask of a workspace has no workspace of its own");

        p->work = p;
    }

    if (s->set == setprofile && (*level = oneof (own, levels, l_max + 1)) < 0)
        fail (pos, "there is no profile `%s`", own);

    if (s->set == setgoal)
        push (&p->goals, (struct goal){ .name = own });

    return s;
}

/* Return a cask in FOLDER that begins with what its workspace W says.  */
static cask_t *
begin (const char *folder, const cask_t *w)
{
    static const cask_t plain
        = { .level = -1,
            .feats = { f_default, 0 },
            .profiles = { [l_size] = { .lto = lto_thin },
                          [l_fast] = { .lto = lto_thin },
                          [l_max] = { .lto = lto_full,
                                      .machine = { .cpu = "native" } } } };
    cask_t *p = take (sizeof *p);

    *p = plain;
    p->folder = folder;
    p->version = "0.0.0";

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
    const char *path = joined (folder, "cask.lem");
    uint32_t f = fileopen (path);

    push (&probes, path);

    if (!f)
        die ("there is no %s; `lem init` makes one", path);

    cask_t *p = begin (folder, w);
    const char *at = files.at[f].text, *start = at;
    const struct section *section = NULL;
    int level = 0;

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
            section = opensection (p, line, &level, pos);
            continue;
        }

        if (!sign)
            fail (pos, "write `key = value`");

        char *key = trimmed (line, sign),
             *value = trimmed (sign + 1, line + strlen (line));

        if (!section)
            fail (pos, "`%s` stands before the first section, such as [cask]",
                  key);

        if (!*value)
            fail (pos, "`%s` has no value", key);

        /* Files are named as seen from this one.  */
        if (section->isnamed
            && (!strcmp (key, "script") || !strcmp (key, "root")))
            value = print ("%s", joined (folder, value));

        section->set (p, level, key, value, pos);
    }

    if (!p->name && p->work != p)
        fail (files.at[f].base, "a cask needs a `name` under [cask]");

    if (!strcmp (p->version, "work"))
    {
        p->version = p->work ? p->work->common : NULL;

        if (!p->version)
            fail (files.at[f].base, "[work] gives no `version`");
    }

    return p;
}
