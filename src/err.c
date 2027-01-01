/* err.c - Errors.

   Part of the Melo project, under the MIT License.
   SPDX-License-Identifier: MIT.  */

#include "melo.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Errors.  */

uint32_t errors, warnings, here;
bool istrial;
__thread trap_t *traps;
__thread struct wrong *holder;

/* More errors than this are only counted.  */
#define mosterrors 20

/* Whether what is told now was told before, as something generic can be wrong
   for each of its types.  Its notes are left out as well.  */
static bool isagain;

/* Return whether an error or a warning is new.  */
static bool
isnew (uint32_t pos, const char *format, va_list args)
{
    static map_t told;
    char text[1024];
    va_list again;

    if (istrial)
        return false;

    va_copy (again, args);

    int n = vsnprintf (text, sizeof text, format, again);

    va_end (again);

    size_t size = n < (int)sizeof text ? (size_t)n : sizeof text - 1;
    uint32_t *at = mapat (&told, hashof (text, size, pos) | 1);

    isagain = *at;
    *at = 1;

    return !isagain;
}

/* Print a text of KIND for POS, and the line of the source.  */
static void
tell (uint32_t pos, const char *kind, const char *format, va_list args)
{
    if (errors > mosterrors || isagain || istrial)
        return;

    if (!pos)
    {
        fprintf (stderr, "%s: ", kind);
        vfprintf (stderr, format, args);
        fputc ('\n', stderr);

        return;
    }

    uint32_t line, column;
    const file_t *f = fileat (pos, &line, &column);
    const char *start = f->text + (pos - f->base) - (column - 1);

    fprintf (stderr, "%s:%u:%u: %s: ", f->path, line, column, kind);
    vfprintf (stderr, format, args);
    fprintf (stderr, "\n%5u | %.*s\n      | ", line, (int)strcspn (start, "\n"),
             start);

    for (uint32_t i = 0; i + 1 < column; i++)
        fputc (start[i] == '\t' ? '\t' : ' ', stderr);

    fputs ("^\n", stderr);
}

void
report (uint32_t pos, const char *format, ...)
{
    va_list args;

    va_start (args, format);
    errors += isnew (pos, format, args);
    tell (pos, "error", format, args);
    va_end (args);
}

void
warn (uint32_t pos, const char *format, ...)
{
    va_list args;

    va_start (args, format);
    warnings += isnew (pos, format, args);
    tell (pos, "warning", format, args);
    va_end (args);
}

void
note (uint32_t pos, const char *format, ...)
{
    va_list args;

    va_start (args, format);
    tell (pos, "note", format, args);
    va_end (args);
}

void
leave (void)
{
    if (!traps)
        endnow (1);

    longjump (traps->buffer);
}

void
fail (uint32_t pos, const char *format, ...)
{
    va_list args;

    pos = pos ? pos : here;
    va_start (args, format);

    if (holder)
    {
        char *text = take (1024);

        vsnprintf (text, 1024, format, args);
        va_end (args);
        *holder = (struct wrong){ pos, text };
        leave ();
    }

    errors += isnew (pos, format, args);
    tell (pos, "error", format, args);
    va_end (args);
    leave ();
}

void
die (const char *format, ...)
{
    char text[8192] = "melo: ";
    size_t n = strlen (text);
    va_list args;

    va_start (args, format);
    vsnprintf (text + n, sizeof text - n - 1, format, args);
    va_end (args);

    /* In one piece, as others can write there at the same time.  */
    fputs (strcat (text, "\n"), stderr);
    endnow (1);
}
