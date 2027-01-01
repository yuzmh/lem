/* mem.c - Memory, maps and hashes.

   Part of the Melo project, under the MIT License.
   SPDX-License-Identifier: MIT.  */

#include "melo.h"
#include <string.h>

/* Memory.  */

/* AddressSanitizer does not know who uses a block of an arena.  With it, no
   block is used twice, so that it sees each one that is read too late, and
   nobody has the bytes behind a block.  */
#ifdef __SANITIZE_ADDRESS__
#include <sanitizer/asan_interface.h>
#define istwice false
#define fence 64
#define poison ASAN_POISON_MEMORY_REGION
#define unpoison ASAN_UNPOISON_MEMORY_REGION
#else
#define istwice true
#define fence 0
#define poison(at, size) ((void)0)
#define unpoison(at, size) ((void)0)
#endif

/* The most items of a table.  Trees, the longest tables, have about one for
   each four bytes of the source.  */
#define mostitems (UINT64_C (1) << 28)

/* The bytes that come from the system at once: a large page of most
   processors.  A thread takes a part of them, as most of a chunk of its own
   would stay empty.  */
#define chunk ((size_t)2 << 20)
#define piece (chunk / 16)

void *
pages (size_t size)
{
    void *at = mapmemory (mostitems * size, true);

    if (!at)
        die ("there are no addresses for a table");

    advise (at, chunk, false);

    return at;
}

/* Return SIZE new bytes of zeros from the system.  */
static void *
fresh (size_t size, bool islazy)
{
    void *at = mapmemory (size, islazy);

    if (!at)
        die ("there is no memory");

    return at;
}

void *
room (size_t size)
{
    return fresh (size, true);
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

/* Return SIZE bytes of the chunk that all threads share.  */
static void *
share (size_t size)
{
    static char *next;
    static size_t left;

    takelock (l_memory);

    if (size > left)
    {
        bool isfirst = !next;

        next = fresh (chunk, false);
        left = chunk;

        /* All of a chunk is used soon, so it comes as one large page, or else
           all at once.  Small programs only need a little of the first one.  */
        advise (next, chunk, !isfirst);
    }

    char *at = next;

    next += size;
    left -= size;
    droplock (l_memory);

    return at;
}

void *
take (size_t size)
{
    size = (size + 15) & ~(size_t)15;

    /* A large block gets its own memory, and the rest stays in use.  */
    if (size > piece / 4 && size > arena.left)
        return size > chunk / 4 ? fresh (size, false) : share (size);

    if (size > arena.left)
    {
        arena.next = share (piece);
        arena.left = piece;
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
    {
        at = take (((size_t)1 << c) + fence);
        poison ((char *)at + ((size_t)1 << c), fence);

        return at;
    }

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

    if (istwice)
    {
        memcpy (at, &arena.spare[c], sizeof at);
        arena.spare[c] = at;
    }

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
    size_t old = *cap * size, most = old ? old * 2 : size * 2;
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

    pushall (b, from, size);

    return at;
}

void
addzeros (chars_t *b, uint32_t part)
{
    static const char zeros[64];

    while (b->n % part)
    {
        uint32_t rest = part - b->n % part;

        addbytes (b, zeros, rest < sizeof zeros ? rest : sizeof zeros);
    }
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

map_t maps[m_last];

/* Files of what was read.  */

void
walkbytes (struct store *w, void *at, size_t size)
{
    static const char zeros[8];
    size_t rest = -size & 7;

    if (!w->isread)
    {
        addbytes (&w->out, at, size);
        addbytes (&w->out, zeros, rest);

        return;
    }

    if ((size_t)(w->end - w->at) < size + rest)
        die ("a file of the cache is too short");

    if (size)
        memcpy (at, w->at, size);

    w->at += size + rest;
}

void
walkpages (struct store *w, void *at, size_t size)
{
    uint64_t from = w->tables.n;

    if (size < largestpage)
    {
        walkbytes (w, at, size);

        return;
    }

    walkone (w, &from);

    /* What is behind the table in its last page is zero, as in memory.  */
    if (!w->isread)
    {
        /* The gaps between trees go along.  */
        unpoison (at, size);
        addbytes (&w->tables, at, size);
        addzeros (&w->tables, largestpage);
    }
    else if (w->file < 0 || !mapover (at, size, w->file, w->from + from))
        memcpy (at, w->pages + from, size);
}

void
walktext (struct store *w, const char **text)
{
    uint64_t size = !w->isread && *text ? strlen (*text) + 1 : 0;

    walkone (w, &size);

    if (!w->isread)
    {
        walkbytes (w, (void *)*text, size);

        return;
    }

    *text = size ? w->at : NULL;
    w->at += (size + 7) & ~UINT64_C (7);
}

void
walkpath (struct store *w, const char **path)
{
    size_t n = strlen (w->home);
    const char *at = *path;

    /* No path begins with such a byte.  */
    if (!w->isread && at && !strncmp (at, w->home, n) && at[n] == '/')
        at = print ("\1%s", at + n);

    walktext (w, &at);

    if (w->isread)
        *path = at && *at == 1 ? print ("%s%s", w->home, at + 1) : at;
}

void
walkmap (struct store *w, map_t *m)
{
    walkone (w, &m->n);
    walkone (w, &m->cap);

    if (w->isread)
        m->at = m->cap ? lend (m->cap * sizeof *m->at) : NULL;

    walkbytes (w, m->at, m->cap * sizeof *m->at);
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

    /* A processor does three of these at once, as none waits for another.  */
    if (size > 96)
    {
        uint64_t x = h, y = h;

        for (; end - at > 48; at += 48)
        {
            h = mix (word8 (at) ^ 0xe7037ed1a0b428dbu, word8 (at + 8) ^ h);
            x = mix (word8 (at + 16) ^ 0x8ebc6af09c88c6e3u,
                     word8 (at + 24) ^ x);
            y = mix (word8 (at + 32) ^ 0x589965cc75374cc3u,
                     word8 (at + 40) ^ y);
        }

        h ^= x ^ y;
    }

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
keyadd (melokey_t *k, const void *bytes, size_t size)
{
    k->a = hashof (bytes, size, k->a);
    k->b = hashof (bytes, size, k->b ^ 0x589965cc75374cc3u);
}

void
keynum (melokey_t *k, uint64_t n)
{
    k->a = mix (k->a ^ 0xe7037ed1a0b428dbu, n ^ 0x8ebc6af09c88c6e3u);
    k->b = mix (k->b ^ 0x589965cc75374cc3u, n ^ 0x1d8e4e27c47d124fu) + n;
}

void
keytext (melokey_t *k, const char *text)
{
    keyadd (k, text, strlen (text));
}

void
keysym (melokey_t *k, sym_t s)
{
    keyadd (k, textof (s), lenof (s));
}
