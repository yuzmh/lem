// Parses 8 MB of words and numbers eight times, one byte after the other.
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>

enum
{
    SIZE = 8 * 1024 * 1024
};

typedef struct
{
    uint64_t numbers, words, hash;
} totals;

// Words of small letters and numbers, with blanks between them.
static void
fill (uint8_t *a, size_t n)
{
    uint32_t x = 1;

    for (size_t i = 0; i < n; i++)
    {
        x = x * 1664525u + 1013904223u;

        uint32_t kind = x >> 28;

        a[i] = kind < 3    ? ' '
               : kind < 4  ? '\n'
               : kind < 10 ? '0' + (x >> 8) % 10
                           : 'a' + (x >> 8) % 26;
    }
}

static totals
parse (const uint8_t *a, size_t n, uint64_t seed)
{
    totals t = { 0, 0, seed };
    uint64_t number = 0;
    int word = 0;

    for (size_t i = 0; i < n; i++)
    {
        uint8_t c = a[i];

        if (c >= '0' && c <= '9')
            number = number * 10 + (c - '0');
        else
        {
            t.numbers += number;
            number = 0;
        }

        if (c >= 'a' && c <= 'z')
        {
            t.hash = (t.hash ^ c) * 0x100000001b3u;
            word = 1;
        }
        else
        {
            t.words += word;
            word = 0;
        }
    }

    t.numbers += number;
    t.words += word;

    return t;
}

int
main (void)
{
    uint8_t *a = malloc (SIZE);
    totals t = { 0, 0, 0 };
    uint64_t sum = 0;

    if (!a)
        return 1;

    fill (a, SIZE);

    for (int i = 0; i < 8; i++)
    {
        t = parse (a, SIZE, t.hash);
        sum += t.numbers + t.words;
    }

    free (a);

    return (sum ^ t.hash) != 0x4fd05527fcf76760;
}
