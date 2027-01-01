/* file.c - Sources, and files on the disk.

   Part of the Melo project, under the MIT License.
   SPDX-License-Identifier: MIT.  */

#include "melo.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Sources.  */

__typeof__ (files) files;

char *
readall (const char *path, size_t *size)
{
    struct info info;

    if (!lookat (path, &info) || !info.isfile)
        return NULL;

    FILE *f = fopen (path, "rb");
    char *text = f ? malloc (info.size + 1) : NULL;

    if (text)
    {
        /* One read of all goes to TEXT at once.  */
        *size = fread (text, 1, info.size, f);
        text[*size] = 0;
    }

    if (f)
        fclose (f);

    return text;
}

uint32_t
fileadd (const char *path, const char *text, size_t size)
{
    file_t *last = files.at + files.n - 1;
    uint64_t base = files.n > 1 ? (uint64_t)last->base + last->size + 1 : 1;

    if (base + size >= UINT32_MAX)
        die ("the sources have more than 4 GB");

    file_t f = { .path = path, .text = text, .base = base, .size = size };

    push (&f.lines, 0);

    for (const char *at = text; (at = memchr (at, '\n', text + size - at));)
        push (&f.lines, ++at - text);

    files.at[files.n] = f;

    return files.n++;
}

uint32_t
fileopen (const char *path)
{
    size_t size;
    char *text = readall (path, &size);

    return text ? fileadd (path, text, size) : 0;
}

const file_t *
fileat (uint32_t pos, uint32_t *line, uint32_t *column)
{
    uint32_t low = 1, high = files.n;

    while (high - low > 1)
    {
        uint32_t half = (low + high) / 2;

        if (files.at[half].base <= pos)
            low = half;
        else
            high = half;
    }

    const file_t *f = files.at + low;
    uint32_t at = pos - f->base;

    low = 0, high = f->lines.n;

    while (high - low > 1)
    {
        uint32_t half = (low + high) / 2;

        if (f->lines.at[half] <= at)
            low = half;
        else
            high = half;
    }

    *line = low + 1;
    *column = at - f->lines.at[low] + 1;

    return f;
}

const char *
tailof (const char *path)
{
    const char *slash = strrchr (path, '/');

    return slash ? slash + 1 : path;
}
