/* mem.c - Memory, maps and hashes.

   Part of the LEM project, under the MIT License.
   SPDX-License-Identifier: MIT.  */

#include "lem.h"
#include <string.h>
#include <sys/mman.h>

/* Memory.  */

/* AddressSanitizer does not know who uses a block of an arena.  */
#ifdef __SANITIZE_ADDRESS__
#include <sanitizer/asan_interface.h>
#define poison ASAN_POISON_MEMORY_REGION
#define unpoison ASAN_UNPOISON_MEMORY_REGION
#else
#define poison(at, size) ((void)0)
#define unpoison(at, size) ((void)0)
#endif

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

/* Return SIZE new bytes of zeros from the system, below 4 GB if there is room.
   Constants of a program for 32 bits have the addresses of this memory while
   they are computed, and only half of one fits there.  */
static void *
below (size_t size, int flags)
{
    static uintptr_t next = 0x10000000;

    size = (size + 0xffff) & ~(size_t)0xffff;

    uintptr_t want = __atomic_fetch_add (&next, size, __ATOMIC_RELAXED);
    void *at = MAP_FAILED;

    flags |= MAP_PRIVATE | MAP_ANONYMOUS;

    if (want + size <= 0x70000000)
        at = mmap ((void *)want, size, PROT_READ | PROT_WRITE,
                   flags | MAP_FIXED_NOREPLACE, -1, 0);
    else
        __atomic_fetch_sub (&next, size, __ATOMIC_RELAXED);

    if (at == MAP_FAILED)
        at = mmap (NULL, size, PROT_READ | PROT_WRITE, flags, -1, 0);

    if (at == MAP_FAILED)
        die ("there is no memory");

    return at;
}

void *
room (size_t size)
{
    return below (size, MAP_NORESERVE);
}

/* What each thread takes memory from.  Blocks of a list or a map have a power
   of two of bytes, and wait in SPARE for the next one of this size.  So a pass
   has its memory at once, and nothing is lost when an error leaves it.  */
static _Thread_local struct
{
    char *next;
    size_t left;
    void *spare[48];
} arena;

/* The bytes that an arena grows by.  */
#define chunk ((size_t)1 << 20)

void *
take (size_t size)
{
    size = (size + 15) & ~(size_t)15;

    if (size > arena.left)
    {
        /* A large block gets its own memory, and the rest stays in use.  */
        bool isalone = size > chunk / 4;

        if (isalone)
            return below (size, 0);

        /* All of a chunk is used soon, so its pages come at once.  The first
           one is for small programs, which would wait for them.  */
        char *at = below (chunk, arena.next ? MAP_POPULATE : 0);

        arena.next = at;
        arena.left = chunk;
    }

    char *at = arena.next;

    arena.next += size;
    arena.left -= size;

    return at;
}

/* Return the power of two of the smallest block with SIZE bytes.  */
static int
classof (size_t size)
{
    return size <= 16 ? 4 : 64 - __builtin_clzll (size - 1);
}

/* Return a block of class C, whose bytes can be anything.  */
static void *
block (int c)
{
    void *at = arena.spare[c];

    if (!at)
        return take ((size_t)1 << c);

    unpoison (at, (size_t)1 << c);
    memcpy (&arena.spare[c], at, sizeof at);

    return at;
}

void *
lend (size_t size)
{
    return memset (block (classof (size)), 0, size);
}

void
giveback (void *at, size_t size)
{
    int c = classof (size);

    if (!at)
        return;

    memcpy (at, &arena.spare[c], sizeof at);
    arena.spare[c] = at;
    poison (at, (size_t)1 << c);
}

void *
zeros (size_t n, size_t size)
{
    size_t *at = lend (n * size + 16);

    /* The size stands before the items.  */
    *at = n * size + 16;

    return at + 2;
}

void
done (void *at)
{
    if (at)
        giveback ((size_t *)at - 2, ((size_t *)at)[-2]);
}

void *
grow (void *list, uint32_t *cap, size_t size)
{
    size_t old = *cap * size;
    int c = classof (old ? old * 2 : size * 4);
    void *new = block (c);

    if (((size_t)1 << c) / size > UINT32_MAX)
        die ("there is no memory");

    if (old)
        memcpy (new, list, old);

    giveback (list, old);
    *cap = ((size_t)1 << c) / size;

    return new;
}

uint32_t
addbytes (chars_t *b, const void *from, size_t size)
{
    uint32_t at = b->n;

    while (b->cap - b->n < size)
        b->at = grow (b->at, &b->cap, 1);

    if (size)
        memcpy (b->at + at, from, size);

    b->n += size;

    return at;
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
        m->keys = lend (m->cap * sizeof *m->keys);
        m->values = lend (m->cap * sizeof *m->values);

        for (uint32_t i = 0; i < old.cap; i++)
            if (old.keys[i])
            {
                uint32_t at = findkey (m, old.keys[i]);

                m->keys[at] = old.keys[i];
                m->values[at] = old.values[i];
            }

        mapdrop (&old);
    }

    uint32_t i = findkey (m, key);

    if (!m->keys[i])
    {
        m->keys[i] = key;
        m->n++;
    }

    return m->values + i;
}

void
mapdrop (map_t *m)
{
    giveback (m->keys, m->cap * sizeof *m->keys);
    giveback (m->values, m->cap * sizeof *m->values);
    *m = (map_t){ 0 };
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

void
keytext (lemkey_t *k, const char *text)
{
    keyadd (k, text, strlen (text));
}

void
keysym (lemkey_t *k, sym_t s)
{
    keyadd (k, textof (s), lenof (s));
}
