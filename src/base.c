/* base.c - Memory, hashes, names, sources and errors.

   Part of the LEM project, under the MIT License.
   SPDX-License-Identifier: MIT.  */

#include "lem.h"
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

/* Memory.  */

/* The most items of a table.  Trees, the longest tables, have about one for
   each four bytes of the source.  */
#define mostitems (UINT64_C (1) << 28)

void *
pages (size_t size)
{
    void *at = mmap (NULL, mostitems * size, PROT_READ | PROT_WRITE,
                     MAP_PRIVATE | MAP_ANONYMOUS | MAP_NORESERVE, -1, 0);

    if (at == MAP_FAILED)
        die ("there are no addresses for a table");

    return at;
}

void *
take (size_t size)
{
    static char *next;
    static size_t left;

    size = (size + 15) & ~(size_t)15;

    if (size > left)
    {
        left = size > 1 << 20 ? size : 1 << 20;
        next = calloc (1, left);

        if (!next)
            die ("there is no memory");
    }

    char *at = next;

    next += size;
    left -= size;

    return at;
}

void *
grow (void *list, uint32_t *cap, size_t size)
{
    *cap = *cap ? *cap * 2 : 8;
    list = realloc (list, *cap * size);

    if (!list)
        die ("there is no memory");

    return list;
}

/* Return the place of KEY in M, or the free one for it.  */
static uint32_t
findkey (const map_t *m, uint64_t key)
{
    uint32_t i = (key * 0x9e3779b97f4a7c15u >> 32) & (m->cap - 1);

    while (m->keys[i] && m->keys[i] != key)
        i = (i + 1) & (m->cap - 1);

    return i;
}

uint32_t *
mapat (map_t *m, uint64_t key)
{
    if (m->n * 4 >= m->cap * 3)
    {
        map_t old = *m;

        m->cap = old.cap ? old.cap * 2 : 64;
        m->keys = calloc (m->cap, sizeof *m->keys);
        m->values = calloc (m->cap, sizeof *m->values);

        if (!m->keys || !m->values)
            die ("there is no memory");

        for (uint32_t i = 0; i < old.cap; i++)
            if (old.keys[i])
            {
                uint32_t at = findkey (m, old.keys[i]);

                m->keys[at] = old.keys[i];
                m->values[at] = old.values[i];
            }

        free (old.keys);
        free (old.values);
    }

    uint32_t i = findkey (m, key);

    if (!m->keys[i])
    {
        m->keys[i] = key;
        m->n++;
    }

    return m->values + i;
}

uint32_t
mapget (const map_t *m, uint64_t key)
{
    return m->cap ? m->values[findkey (m, key)] : 0;
}

/* Hashes.  */

/* Return both halves of a product, mixed.  */
static uint64_t
mix (uint64_t a, uint64_t b)
{
    uwide_t p = (uwide_t)a * b;

    return (uint64_t)p ^ (uint64_t)(p >> 64);
}

uint64_t
hashof (const void *bytes, size_t size, uint64_t seed)
{
    const char *at = bytes;
    uint64_t h = seed ^ 0xa0761d6478bd642fu, a, b;

    for (size_t left = size; left; at += 16)
    {
        a = b = 0;

        if (left >= 16)
        {
            memcpy (&a, at, 8);
            memcpy (&b, at + 8, 8);
            left -= 16;
        }
        else
        {
            memcpy (&a, at, left < 8 ? left : 8);

            if (left > 8)
                memcpy (&b, at + 8, left - 8);

            left = 0;
        }

        h = mix (a ^ 0xe7037ed1a0b428dbu, b ^ h);
    }

    return mix (h ^ size, 0x8ebc6af09c88c6e3u);
}

void
keyadd (lemkey_t *k, const void *bytes, size_t size)
{
    k->a = hashof (bytes, size, k->a);
    k->b = hashof (bytes, size, k->b ^ 0x589965cc75374cc3u);
}

void
keynum (lemkey_t *k, uint64_t n)
{
    k->a = mix (k->a ^ 0xe7037ed1a0b428dbu, n ^ 0x8ebc6af09c88c6e3u);
    k->b = mix (k->b ^ 0x589965cc75374cc3u, n ^ 0x1d8e4e27c47d124fu) + n;
}

/* Names.  */

struct name
{
    const char *text;
    uint32_t size;
};

static table (struct name) names;
static map_t nameby;

sym_t
intern (const char *text, size_t size)
{
    uint64_t hash = hashof (text, size, 0) | 1;

    if (!names.at)
        reserve (&names);

    for (;; hash += 2)
    {
        uint32_t *at = mapat (&nameby, hash);

        if (!*at)
        {
            char *copy = take (size + 1);

            memcpy (copy, text, size);
            *at = names.n;
            names.at[names.n++] = (struct name){ copy, size };
        }

        struct name *n = names.at + *at;

        if (n->size == size && !memcmp (n->text, text, size))
            return *at;
    }
}

sym_t
symof (const char *text)
{
    return intern (text, strlen (text));
}

const char *
textof (sym_t s)
{
    return s ? names.at[s].text : "";
}

uint32_t
lenof (sym_t s)
{
    return s ? names.at[s].size : 0;
}

char *
print (const char *format, ...)
{
    va_list args, again;

    va_start (args, format);
    va_copy (again, args);

    int n = vsnprintf (NULL, 0, format, args);
    char *text = take (n + 1);

    vsnprintf (text, n + 1, format, again);
    va_end (args);
    va_end (again);

    return text;
}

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

uint32_t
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

/* Errors.  */

uint32_t errors, here;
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
