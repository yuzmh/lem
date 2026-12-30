/* args.c - The command line, and its help.

   Part of the LEM project, under the MIT License.
   SPDX-License-Identifier: MIT

   One table has the commands, and one the flags.  Each flag says which commands
   know it, what it takes, and where that goes.  Reading, checking and the help
   all come from these tables.  */

#include "tool/tool.h"
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define countin(x) (sizeof (x) / sizeof *(x))

struct args args = { .level = -1, .lto = -1, .output = -1 };

static const struct command
{
    const char *name, *argument, *what;
} commands[] = {
    [c_new] = { "new", "PATH", "make a cask, with `.` in this folder" },
    [c_build] = { "build", "[FILE]", "build a cask, or one file" },
    [c_run] = { "run", "[FILE] [-- ARGUMENTS]", "build and run it" },
    [c_check] = { "check", "[FILE]", "only look for errors" },
    [c_test] = { "test", "[FILE]", "run the tests, or the measurements" },
    [c_clean] = { "clean", "", "remove " outside " and " hidden },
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
#define make (in (c_build) | in (c_run) | in (c_test))
#define any (make | in (c_check))

/* The names that `-l`, `-b` and so on take, up to a NULL.  */
static const char *const ltos[] = { "none", "thin", "full", NULL };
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
    { "Flags", 'b', f_yes, in (c_test), &args.isbench, NULL,
      "measure the functions with #[bench]", NULL },
    { "Flags", 'f', f_text, in (c_test), &args.filter, "TEXT",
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
    { "Flags", 'n', f_yes, any, &options.isalone, NULL, "without `core`",
      NULL },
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
    { "Target", 'e', f_text, in (c_run) | in (c_test), &options.runner,
      "PROGRAM", "what runs programs of the target", NULL },
    { "Output", 'c', f_yes, in (c_check), &options.ischecks, NULL,
      "show the checks that stay for run time", NULL },
    { "Output", 'm', f_yes, in (c_check), &args.ismir, NULL,
      "print MIR before its passes", NULL },
    { "Output", 't', f_yes, any, &options.istimed, NULL,
      "show how long each step takes", NULL },
    { "Output", 'w', f_yes, any, &options.isstrict, NULL, "warnings are errors",
      NULL },
    { "Output", 'q', f_yes, any | in (c_update), &options.isquiet, NULL,
      "say less", NULL },
};

/* Return NAMES as one text.  */
static const char *
joinnames (const char *const *names, size_t n)
{
    char *all = "";

    for (size_t i = 0; i < n && names[i]; i++)
        all = print ("%s%s%s", all, i ? ", " : "", names[i]);

    return all;
}

/* The names of the profiles have no NULL behind them.  */
#define mostchoices(f) ((f)->choices == levels ? l_max + 1 : SIZE_MAX)

/* Print how the command C is written.  */
static void
usage (FILE *to, int c)
{
    if (c < 0)
        fprintf (to, "Usage: lem COMMAND [FLAGS]\n");
    else
        fprintf (to, "Usage: lem %s%s%s%s\n", commands[c].name,
                 c == c_clean ? "" : " [FLAGS]",
                 *commands[c].argument ? " " : "", commands[c].argument);
}

/* Print one line of the help.  */
static void
line (const char *name, const char *what)
{
    printf ("  %-16s%s\n", name, what);
}

/* Explain the command C, or all of them if it is -1.  */
static _Noreturn void
help (int c)
{
    if (c < 0)
    {
        printf ("LEM " LEM_VERSION ", a systems language\n\n");
        usage (stdout, c);
        printf ("\nCommands:\n");

        for (size_t i = 0; i < countin (commands); i++)
            line (i == c_clean
                      ? commands[i].name
                      : print ("%s, %c", commands[i].name, *commands[i].name),
                  commands[i].what);

        printf ("\nFlags:\n");
        line ("-h", "this help, or that of a command");
        line ("-v", "the version");
        line ("-d", "read a text, and write the names in it as in LEM");
        exit (0);
    }

    printf ("lem %s: %s\n\n", commands[c].name, commands[c].what);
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
              f->choices ? print ("%s: %s", f->what,
                                  joinnames (f->choices, mostchoices (f)))
                         : f->what);
    }

    if (in (c) & any)
        printf ("\n`list` shows what there is for -x, -a, -i and -s.\n");

    exit (0);
}

/* Say what is wrong with the command line for C, and end.  */
static _Noreturn void
wrong (int c, const char *text)
{
    fprintf (stderr, "lem: %s\n\n", text);
    usage (stderr, c);
    fprintf (stderr, "`lem %s%s-h` explains it.\n",
             c < 0 ? "" : commands[c].name, c < 0 ? "" : " ");
    exit (1);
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

/* Return the command that TEXT names, in full or by its letter.  `c` is check,
   so that nobody removes things by mistake.  */
static int
findcommand (const char *text)
{
    int near = -1;

    for (int c = 0; c < (int)countin (commands); c++)
    {
        const char *name = commands[c].name;

        if (!strcmp (name, text)
            || (c != c_clean && *text == *name && !text[1]))
            return c;

        if (strlen (text) > 2 && distance (text, name) <= 2)
            near = c;
    }

    wrong (-1, near < 0 ? print ("there is no command `%s`", text)
                        : print ("there is no command `%s`; do you mean `%s`?",
                                 text, commands[near].name));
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

/* Take apart `NAME=VALUE`.  Return the value, or NULL if there is none.  */
static char *
split (char *text)
{
    char *sign = strchr (text, '=');

    if (sign)
        *sign++ = 0;

    return sign;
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
        size_t n = 0;

        while (n < mostchoices (f) && f->choices[n])
            n++;

        int i = oneof (value, f->choices, n);

        if (i < 0)
            wrong (c, print ("-%c has no `%s`; it takes %s", f->letter, value,
                             joinnames (f->choices, n)));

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

        char *to = split (value);

        if (!to || !setmachine (&args.machine, value, to, 0))
            wrong (c, print ("-s has no setting `%s`; `-s list` shows them",
                             value));
        break;
    }

    case f_define:
    {
        char *to = split (value);

        push (&options.defines, symof (value));
        push (&options.defines, symof (to ? to : "true"));
        break;
    }
    }
}

/* Read the flags in X, such as `-g`, `-gt` or `-o:max`.  NEXT is the argument
   behind it.  Return whether that was a value.  */
static bool
readflags (char *x, char *next)
{
    int c = args.command;

    for (char *at = x + 1; *at; at++)
    {
        if (*at == 'h')
            help (c);

        const struct flag *f = findflag (*at);

        if (!f)
            wrong (c, print ("there is no flag `%s`",
                             at[1] || at > x + 1 ? x : print ("-%c", *at)));

        if (!f->value)
        {
            if (at[1] == ':')
                wrong (c, print ("-%c takes no value", *at));

            use (f, NULL);
            continue;
        }

        /* A value stands behind a colon, or is the next argument.  */
        bool isown = at[1] == ':';

        if (at[1] && !isown)
            wrong (c, print ("write `-%c %s`, and not `%s`", *at, f->value, x));

        if (!isown && !next)
            wrong (c, print ("-%c needs a value: %s", *at, f->value));

        use (f, isown ? at + 2 : next);

        return !isown;
    }

    return false;
}

/* Copy the text that comes in, with names in place of symbols.  */
static void
readsymbols (void)
{
    char *text = NULL;
    size_t room = 0;

    while (getline (&text, &room, stdin) > 0)
        for (char *at = text; *at;)
        {
            size_t n = 0;

            while (at[n] == '_' || isalnum ((unsigned char)at[n]))
                n++;

            /* Some systems write one more `_` before each symbol.  */
            char *word = print ("%.*s", (int)n, at);
            const char *name = demangled (word + !strncmp (word, "__L", 3));

            if (name)
                fputs (name, stdout);
            else
                fwrite (at, 1, n ? n : 1, stdout);

            at += n ? n : 1;
        }

    free (text);
}

void
readargs (int argc, char **argv)
{
    if (argc < 2 || !strcmp (argv[1], "-h"))
        help (-1);

    if (!strcmp (argv[1], "-v"))
    {
        puts ("lem " LEM_VERSION);
        exit (0);
    }

    if (!strcmp (argv[1], "-d"))
    {
        readsymbols ();
        exit (0);
    }

    if (*argv[1] == '-')
        wrong (-1, print ("a command stands before `%s`", argv[1]));

    int c = args.command = findcommand (argv[1]);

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
}
