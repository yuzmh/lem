/* file.c - Sources, and files on the disk.

   Part of the LEM project, under the MIT License.
   SPDX-License-Identifier: MIT.  */

#include "lem.h"
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

/* Sources.  */

__typeof__ (files) files;

char *
readall (const char *path, size_t *size)
{
    int fd = open (path, O_RDONLY | O_CLOEXEC);
    struct stat info;

    if (fd < 0)
        return NULL;

    if (fstat (fd, &info) || !S_ISREG (info.st_mode))
        return close (fd), NULL;

    char *text = malloc (info.st_size + 1);
    size_t have = 0;

    while (text && have < (size_t)info.st_size)
    {
        ssize_t n = read (fd, text + have, info.st_size - have);

        if (n <= 0)
            break;

        have += n;
    }

    close (fd);

    if (!text)
        return NULL;

    text[have] = 0;
    *size = have;

    return text;
}

bool
writeall (const char *path, const void *bytes, size_t size)
{
    char *new = malloc (strlen (path) + 8);

    if (!new)
        return false;

    sprintf (new, "%s.XXXXXX", path);

    int fd = mkstemp (new);
    size_t done = 0;

    while (fd >= 0 && done < size)
    {
        ssize_t n = write (fd, (const char *)bytes + done, size - done);

        if (n <= 0)
            break;

        done += n;
    }

    bool good = fd >= 0 && !fchmod (fd, 0644);

    if (fd >= 0)
        good = !close (fd) && good && done == size && !rename (new, path);

    if (fd >= 0 && !good)
        unlink (new);

    free (new);

    return good;
}

/* Return the number of a new file with this text.  */
static uint32_t
filetext (const char *path, const char *text, size_t size)
{
    file_t *last = files.at + files.n - 1;
    uint64_t base = files.n > 1 ? (uint64_t)last->base + last->size + 1 : 1;

    if (base + size >= UINT32_MAX)
        die ("the sources have more than 4 GB");

    file_t f = { path, text, base, size, { 0 } };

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

    return text ? filetext (path, text, size) : 0;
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
