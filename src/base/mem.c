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

/* The bytes that an arena grows by: a large page of most processors.  */
#define chunk ((size_t)2 << 20)

void *
pages (size_t size)
{
    void *at = mmap (NULL, mostitems * size, PROT_READ | PROT_WRITE,
                     MAP_PRIVATE | MAP_ANONYMOUS | MAP_NORESERVE, -1, 0);

    if (at == MAP_FAILED)
        die ("there are no addresses for a table");

    /* To clear a large page takes longer than to check a small program.  */
    madvise (at, chunk, MADV_NOHUGEPAGE);

    return at;
}

/* Return SIZE new bytes of zeros from the system, below 4 GB if there is room.
   Constants of a program for 32 bits have the addresses of this memory while
   they are computed, and only half of one fits there.  */
static void *
below (size_t size, int flags)
{
    /* Whole chunks have addresses of their own, which stay aligned.  */
    static uintptr_t nexts[] = { 0x10000000, 0x50000000 };
    static const uintptr_t ends[] = { 0x50000000, 0x70000000 };
    int i = size % chunk != 0;

    size = (size + 0xffff) & ~(size_t)0xffff;

    uintptr_t want = __atomic_fetch_add (&nexts[i], size, __ATOMIC_RELAXED);
    void *at = MAP_FAILED;

    flags |= MAP_PRIVATE | MAP_ANONYMOUS;

    if (want + size <= ends[i])
        at = mmap ((void *)want, size, PROT_READ | PROT_WRITE,
                   flags | MAP_FIXED_NOREPLACE, -1, 0);
    else
        __atomic_fetch_sub (&nexts[i], size, __ATOMIC_RELAXED);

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

        char *at = below (chunk, 0);

        /* All of a chunk is used soon, so it comes as one large page, or else
           all at once.  Small programs only need a part of the first one. */
        if (arena.next)
        {
            madvise (at, chunk, MADV_HUGEPAGE);
            madvise (at, chunk, MADV_POPULATE_WRITE);
        }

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
grow (void *list, uint32_t *cap, size_t size, uint32_t want)
{
    size_t old = *cap * size, most = old ? old * 2 : size * 8;
    int c = classof (most > want * size ? most : want * size);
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
        b->at = grow (b->at, &b->cap, 1, 0);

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

    while (m->at[i].key && m->at[i].key != key)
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
        m->at = lend (m->cap * sizeof *m->at);

        for (uint32_t i = 0; i < old.cap; i++)
            if (old.at[i].key)
                m->at[findkey (m, old.at[i].key)] = old.at[i];

        mapdrop (&old);
    }

    struct slot *s = m->at + findkey (m, key);

    m->n += !s->key;
    s->key = key;

    return &s->value;
}

void
mapdrop (map_t *m)
{
    giveback (m->at, m->cap * sizeof *m->at);
    *m = (map_t){ 0 };
}

uint32_t
mapget (const map_t *m, uint64_t key)
{
    return m->cap ? m->at[findkey (m, key)].value : 0;
}

/* Hashes.  */

/* Return both halves of a product, mixed.  */
static uint64_t
mix (uint64_t a, uint64_t b)
{
    uwide_t p = (uwide_t)a * b;

    return (uint64_t)p ^ (uint64_t)(p >> 64);
}

/* Return the 4 or 8 bytes at AT.  */
static inline uint64_t
word4 (const char *at)
{
    uint32_t x;

    memcpy (&x, at, sizeof x);

    return x;
}

static inline uint64_t
word8 (const char *at)
{
    uint64_t x;

    memcpy (&x, at, sizeof x);

    return x;
}

uint64_t
hashof (const void *bytes, size_t size, uint64_t seed)
{
    const char *at = bytes, *end = at + size;
    uint64_t h = seed ^ 0xa0761d6478bd642fu, a = 0, b = 0;

    for (; end - at > 16; at += 16)
        h = mix (word8 (at) ^ 0xe7037ed1a0b428dbu, word8 (at + 8) ^ h);

    /* The last words can overlap, so no byte is read alone.  */
    size_t left = end - at;

    if (left >= 8)
        a = word8 (at), b = word8 (end - 8);
    else if (left >= 4)
        a = word4 (at), b = word4 (end - 4);
    else if (left)
        a = (uint64_t)(uint8_t)at[0] << 16
            | (uint64_t)(uint8_t)at[left / 2] << 8 | (uint8_t)end[-1];

    h = mix (a ^ 0xe7037ed1a0b428dbu, b ^ h);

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
