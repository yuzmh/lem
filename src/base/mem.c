/* mem.c - Memory, maps and hashes.

   Part of the LEM project, under the MIT License.
   SPDX-License-Identifier: MIT.  */

#include "lem.h"
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>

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
