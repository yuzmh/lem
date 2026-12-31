/* args.c - The command line, and its help.

   Part of the Melo project, under the MIT License.
   SPDX-License-Identifier: MIT

   One table has the commands, and one the flags.  Each flag says which commands
   know it, what it takes, and where that goes.  Reading, checking and the help
   all come from these tables.  */

#include "tool/tool.h"
#include <ctype.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

struct args args = { .level = -1, .lto = -1, .output = -1 };

static const struct command
{
    const char *name, *argument, *what;
} commands[] = {
    [c_new] = { "new", "PATH", "make a cask, with `.` in this folder" },
    [c_build] = { "build", "[FILE]", "build a cask, or one file" },
    [c_run] = { "run", "[FILE] [-- ARGUMENTS]", "build and run it" },
    [c_check] = { "check", "[FILE]", "only look for errors" },
    [c_test] = { "test", "[FILE]", "run the functions with #[test]" },
    [c_bench] = { "bench", "[FILE]", "measure the functions with #[bench]" },
    [c_add] = { "add", "PLACE", "need another cask: a folder, or an address" },
    [c_prune] = { "prune", "", "remove what no program needs any more" },
    [c_clean]
    = { "clean", "", "remove " outside ", the programs and the cache" },
    [c_update] = { "update", "", "take the newest casks from Git" },
};

/* What a flag does with its value.  */
enum takes
{
    f_yes,    /* Nothing: it sets a bool.  */
    f_text,   /* Keeps it.  */
    f_choice, /* Keeps its number in the choices.  */
    f_number,
    f_set,   /* Changes a setting of the machine.  */
    f_define /* Adds a name and a value for `when`.  */
};

/* Sets of commands.  */
#define in(c) (1 << (c))
#define tests (in (c_test) | in (c_bench))
#define make (in (c_build) | in (c_run) | tests)
#define any (make | in (c_check))

/* The names that `-l`, `-b` and so on take, up to a NULL.  */
const char *const ltos[] = { "none", "thin", "full", NULL };
static const char *const kinds[]
    = { "exe", "dyn", "lib", "obj", "asm", "llvm", "mir", NULL };

static const struct flag
{
    const char *group;
    char letter;
    uint8_t kind;
    uint16_t commands;
    void *to;
    const char *value, *what;
    const char *const *choices;
} flags[] = {
    { "Flags", 'l', f_yes, in (c_new), &args.islibrary, NULL,
      "a library, and not a program", NULL },
    { "Flags", 'w', f_yes, in (c_new), &args.iswork, NULL,
      "a workspace, for several casks", NULL },
    { "Flags", 'l', f_yes, in (c_update), &args.islist, NULL,
      "only list the casks, and change nothing", NULL },

    { "Flags", 'n', f_text, in (c_add), &args.name, "NAME",
      "what the source calls it", NULL },
    { "Flags", 't', f_text, in (c_add), &args.version, "VERSION",
      "a tag, a branch or a commit of the repository", NULL },

    { "Flags", 'f', f_text, tests, &args.filter, "TEXT",
      "only those with TEXT in their name", NULL },
    { "Flags", 'p', f_yes, in (c_test), &options.istold, NULL,
      "print what good tests print, too", NULL },
    { "Flags", 'k', f_text, any, &args.only, "NAME",
      "only this cask of the workspace", NULL },
    { "Flags", 'o', f_choice, make, &args.level, "PROFILE",
      "how much to optimize", levels },
    { "Flags", 'l', f_choice, make, &args.lto, "LTO",
      "what the linker optimizes", ltos },
    { "Flags", 'b', f_choice, in (c_build), &args.output, "KIND",
      "what to make", kinds },
    { "Flags", 'p', f_text, in (c_build), &args.path, "PATH",
      "where the result goes", NULL },
    { "Flags", 'g', f_yes, make, &options.isdebug, NULL,
      "with information for debuggers", NULL },
    { "Flags", 'd', f_define, any, NULL, "NAME=VALUE",
      "a value for #[when(...)]", NULL },
    { "Flags", 'n', f_yes, any, &options.isalone, NULL,
      "without `core` and `std`", NULL },
    { "Flags", 'j', f_number, any, &options.jobs, "N", "use N threads", NULL },
    { "Target", 'x', f_text, any, &args.target, "TARGET",
      "build for it, such as linux/aarch64-gnu", NULL },
    { "Target", 'a', f_text, any, &args.machine.cpu, "CPU",
      "the processor, such as native", NULL },
    { "Target", 'i', f_text, any, &args.machine.with, "FEATURES",
      "use these too, such as avx2,bmi2", NULL },
    { "Target", 'u', f_text, any, &args.machine.without, "FEATURES",
      "do not use these", NULL },
    { "Target", 's', f_set, any, NULL, "KEY=VALUE",
      "change a setting, such as code=small", NULL },
    { "Target", 'r', f_text, make, &options.root, "FOLDER",
      "where the system of the target is", NULL },
    { "Target", 'e', f_text, in (c_run) | tests, &options.runner, "PROGRAM",
      "what runs programs of the target", NULL },
    { "Output", 'c', f_yes, in (c_check), &options.ischecks, NULL,
      "show the checks that stay for run time", NULL },
    { "Output", 'm', f_yes, in (c_check), &args.ismir, NULL,
      "print MIR before its passes", NULL },
    { "Output", 'p', f_text, in (c_check), &options.proof, "FILE",
      "write why moves and borrows are right", NULL },
    { "Output", 't', f_yes, any, &options.istimed, NULL,
      "show how long each step takes", NULL },
    { "Output", 'w', f_yes, any, &options.isstrict, NULL, "warnings are errors",
      NULL },
    { "Output", 'q', f_yes, any | in (c_update) | in (c_add), &options.isquiet,
      NULL, "say less", NULL },
};

/* Return NAMES as one text.  */
static const char *
joinnames (const char *const *names)
{
    char *all = "";

    for (; *names; names++)
        all = print ("%s%s%s", all, *all ? ", " : "", *names);

    return all;
}

/* Print how the command C is written.  */
static void
usage (FILE *to, int c)
{
    if (c < 0)
        fprintf (to, "Usage: melo COMMAND [FLAGS]\n");
    else
        fprintf (to, "Usage: melo %s%s%s%s\n", commands[c].name,
                 c == c_clean || c == c_prune ? "" : " [FLAGS]",
                 *commands[c].argument ? " " : "", commands[c].argument);
}

/* Print one line of the help.  */
static void
line (const char *name, const char *what)
{
    printf ("  %-16s%s\n", name, what);
}

/* Say what is wrong with the command line for C, and end.  */
static _Noreturn void
wrong (int c, const char *text)
{
    fprintf (stderr, "melo: %s\n\n", text);
    usage (stderr, c);
    fprintf (stderr, "`melo %s%s-h` explains it.\n",
             c < 0 ? "" : commands[c].name, c < 0 ? "" : " ");
    endnow (1);
}

/* Return how many letters have to change to make B from A.  */
static size_t
distance (const char *a, const char *b)
{
    size_t n = strlen (b), row[n + 1];

    for (size_t i = 0; i <= n; i++)
        row[i] = i;

    for (; *a; a++)
    {
        size_t before = row[0]++;

        for (size_t i = 1; i <= n; i++)
        {
            size_t best = before + (*a != b[i - 1]);

            before = row[i];
            best = best < before + 1 ? best : before + 1;
            row[i] = best < row[i - 1] + 1 ? best : row[i - 1] + 1;
        }
    }

    return row[n];
}

/* Return the command that TEXT names, in full or by its letter.  The
   first one with a letter has it, so nobody cleans who wants to check.  */
static int
findcommand (const char *text)
{
    int near = -1;

    for (int c = 0; c < (int)countin (commands); c++)
    {
        const char *name = commands[c].name;

        if (!strcmp (name, text) || (*text == *name && !text[1]))
            return c;

        if (strlen (text) > 2 && distance (text, name) <= 2)
            near = c;
    }

    wrong (-1, near < 0 ? print ("there is no command `%s`", text)
                        : print ("there is no command `%s`; do you mean `%s`?",
                                 text, commands[near].name));
}

/* Explain the command C, or all of them if it is -1.  */
static _Noreturn void
help (int c)
{
    if (c < 0)
    {
        printf ("Melo " MELO_VERSION ", a systems language\n\n");
        usage (stdout, c);
        printf ("\nCommands:\n");

        for (size_t i = 0; i < countin (commands); i++)
        {
            const char *name = commands[i].name;
            char letter[] = { *name, 0 };

            line (findcommand (letter) == (int)i ? print ("%s, %c", name, *name)
                                                 : name,
                  commands[i].what);
        }

        printf ("\nFlags:\n");
        line ("-h", "this help, or that of a command");
        line ("-v", "the version");
        line ("-d", "read a text, and write the names in it as in Melo");
        endnow (0);
    }

    printf ("melo %s: %s\n\n", commands[c].name, commands[c].what);
    usage (stdout, c);

    const char *group = NULL;

    for (const struct flag *f = flags; f < flags + countin (flags); f++)
    {
        if (!(f->commands & in (c)))
            continue;

        if (!group || strcmp (group, f->group))
            printf ("\n%s:\n", group = f->group);

        line (print ("-%c%s%s", f->letter, f->value ? " " : "",
                     f->value ? f->value : ""),
              f->choices ? print ("%s: %s", f->what, joinnames (f->choices))
                         : f->what);
    }

    if (in (c) & any)
        printf ("\n`list` shows what there is for -x, -a, -i and -s.\n");

    endnow (0);
}

/* Return the flag LETTER of the command, or NULL.  */
static const struct flag *
findflag (char letter)
{
    for (const struct flag *f = flags; f < flags + countin (flags); f++)
        if (f->letter == letter && f->commands & in (args.command))
            return f;

    return NULL;
}

/* Do what the flag F asks for with VALUE.  */
static void
use (const struct flag *f, char *value)
{
    int c = args.command;

    switch (f->kind)
    {
    case f_yes:
        *(bool *)f->to = true;
        break;

    case f_text:
        *(const char **)f->to = value;
        break;

    case f_choice:
    {
        int i = oneof (value, f->choices, INT_MAX);

        if (i < 0)
            wrong (c, print ("-%c has no `%s`; it takes %s", f->letter, value,
                             joinnames (f->choices)));

        *(int *)f->to = i;
        break;
    }

    case f_number:
    {
        char *end;
        long n = strtol (value, &end, 10);

        if (*end || n < 1 || n > 256)
            wrong (c, print ("-%c takes a number from 1 to 256", f->letter));

        *(unsigned *)f->to = n;
        break;
    }

    case f_set:
    {
        if (!strcmp (value, "list"))
        {
            args.issettings = true;
            break;
        }

        const char *sign = strchr (value, '=');
        const char *key
            = sign ? print ("%.*s", (int)(sign - value), value) : value;

        if (!sign || !setmachine (&args.machine, key, sign + 1, 0))
            wrong (c,
                   print ("-s has no setting `%s`; `-s list` shows them", key));
        break;
    }

    case f_define:
    {
        const char *sign = strchr (value, '=');
        size_t n = sign ? (size_t)(sign - value) : strlen (value);

        push (&options.defines, intern (value, n));
        push (&options.defines, symof (sign ? sign + 1 : "true"));
        break;
    }
    }
}

/* Read the flags in X, such as `-g` or `-gt`.  NEXT is the argument behind it.
   Return whether that was a value.  */
static bool
readflags (char *x, char *next)
{
    int c = args.command;

    for (char *at = x + 1; *at; at++)
    {
        if (*at == 'h')
            help (c);

        const struct flag *f = findflag (*at);

        if (!f || (f->value && at[1]))
            wrong (c, print ("there is no flag `%s`", x));

        if (!f->value)
        {
            use (f, NULL);
            continue;
        }

        if (!next)
            wrong (c, print ("-%c needs a value: %s", *at, f->value));

        use (f, next);

        return true;
    }

    return false;
}

/* Write WORD, with its name in place of a symbol, and empty it.  */
static void
writeword (chars_t *word)
{
    if (!word->n)
        return;

    push (word, 0);

    /* Some systems write one more `_` before each symbol.  */
    const char *name = demangled (word->at + !strncmp (word->at, "__M", 3));

    fputs (name ? name : word->at, stdout);
    word->n = 0;
}

/* Copy the text that comes in, with names in place of symbols.  */
static void
readsymbols (void)
{
    chars_t word = { 0 };

    for (int c; (c = getchar ()) != EOF;)
    {
        if (c == '_' || isalnum (c))
        {
            push (&word, c);
            continue;
        }

        writeword (&word);
        putchar (c);

        /* What a program writes shows line by line.  */
        if (c == '\n')
            fflush (stdout);
    }

    writeword (&word);
    vecdrop (&word);
}

void
readargs (int argc, char **argv)
{
    if (argc < 2 || !strcmp (argv[1], "-h"))
        help (-1);

    if (!strcmp (argv[1], "-v"))
    {
        puts ("melo " MELO_VERSION);
        endnow (0);
    }

    if (!strcmp (argv[1], "-d"))
    {
        readsymbols ();
        endnow (0);
    }

    if (*argv[1] == '-')
        wrong (-1, print ("a command stands before `%s`", argv[1]));

    int c = args.command = findcommand (argv[1]);

    args.line = argv;

    for (int i = 2; i < argc; i++)
    {
        char *x = argv[i];

        if (!strcmp (x, "--") && c == c_run)
        {
            args.rest = argv + i + 1;
            break;
        }

        if (*x == '-' && x[1])
            i += readflags (x, argv[i + 1]);
        else if (args.file)
            wrong (c, print ("`%s` is one too many", x));
        else
            args.file = x;
    }

    if (args.file && !*commands[c].argument)
        wrong (c, print ("`%s` is one too many", args.file));

    if (!args.file && c == c_new)
        wrong (c, "the new cask needs a PATH");

    if (!args.file && c == c_add)
        wrong (c, "write the folder or the address of a cask");

    /* Windows also writes `\` in paths.  */
    const char *const paths[] = { args.file, args.path, options.root,
                                  options.proof, args.machine.script };

    for (size_t i = 0; i < countin (paths); i++)
        if (paths[i])
            slashes ((char *)paths[i]);
}
