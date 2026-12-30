// Inserts 2 million keys into an open hash table and looks up 4 million.
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>

enum
{
    BITS = 22,
    INSERTS = 2000000
};

typedef struct
{
    uint64_t key, value;
} slot;

static uint64_t
next (uint64_t x)
{
    x ^= x << 13;
    x ^= x >> 7;

    return x ^ x << 17;
}

static size_t
find (const slot *t, uint64_t key)
{
    size_t mask = ((size_t)1 << BITS) - 1;
    size_t at = (key * 0x9e3779b97f4a7c15u) >> (64 - BITS);

    while (t[at].key != 0 && t[at].key != key)
        at = (at + 1) & mask;

    return at;
}

int
main (void)
{
    slot *t = calloc ((size_t)1 << BITS, sizeof (slot));

    if (!t)
        return 1;

    uint64_t x = 1;

    for (uint64_t i = 0; i < INSERTS; i++)
    {
        x = next (x);

        size_t at = find (t, x);

        t[at].key = x;
        t[at].value = i;
    }

    uint64_t sum = 0;

    x = 1;

    // Every second lookup is of a key that is not there.
    for (int i = 0; i < 2 * INSERTS; i++)
    {
        x = next (x);
        sum += t[find (t, x)].value;
    }

    free (t);

    return sum != 1999999000000u;
}
