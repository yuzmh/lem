/* error.c - Errors, and the time.

   Part of the LEM project, under the MIT License.
   SPDX-License-Identifier: MIT.  */

#include "lem.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

/* Errors.  */

uint32_t errors, warnings, here;
trap_t *traps;

/* More errors than this are only counted.  */
#define mosterrors 20

/* Print a text of KIND for POS, and the line of the source.  */
static void
tell (uint32_t pos, const char *kind, const char *format, va_list args)
{
    if (errors > mosterrors)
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

    errors++;
    va_start (args, format);
    tell (pos, "error", format, args);
    va_end (args);
}

void
warn (uint32_t pos, const char *format, ...)
{
    va_list args;

    warnings++;
    va_start (args, format);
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
        exit (1);

    __builtin_longjmp (traps->buffer, 1);
}

void
fail (uint32_t pos, const char *format, ...)
{
    va_list args;

    errors++;
    va_start (args, format);
    tell (pos ? pos : here, "error", format, args);
    va_end (args);
    leave ();
}

void
die (const char *format, ...)
{
    va_list args;

    fputs ("lem: ", stderr);
    va_start (args, format);
    vfprintf (stderr, format, args);
    va_end (args);
    fputc ('\n', stderr);
    exit (1);
}

double
now (void)
{
    struct timespec t;

    clock_gettime (CLOCK_MONOTONIC, &t);

    return t.tv_sec * 1e3 + t.tv_nsec / 1e6;
}
