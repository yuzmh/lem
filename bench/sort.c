// Sorts 10 million u32 with a quicksort that finishes by insertion.
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>

enum
{
    N = 10000000
};

static void
insertion (uint32_t *a, size_t n)
{
    for (size_t i = 1; i < n; i++)
    {
        uint32_t x = a[i];
        size_t k = i;

        for (; k > 0 && a[k - 1] > x; k--)
            a[k] = a[k - 1];

        a[k] = x;
    }
}

static void
swap (uint32_t *a, uint32_t *b)
{
    uint32_t x = *a;

    *a = *b;
    *b = x;
}

static void
sort (uint32_t *a, size_t n)
{
    while (n > 24)
    {
        // The median of the first, middle and last element goes to the end.
        if (a[n / 2] < a[0])
            swap (&a[n / 2], &a[0]);
        if (a[n - 1] < a[0])
            swap (&a[n - 1], &a[0]);
        if (a[n / 2] < a[n - 1])
            swap (&a[n / 2], &a[n - 1]);

        uint32_t pivot = a[n - 1];
        size_t small = 0;

        for (size_t i = 0; i < n - 1; i++)
        {
            uint32_t x = a[i];

            a[i] = a[small];
            a[small] = x;
            small += x < pivot;
        }

        swap (&a[small], &a[n - 1]);
        sort (a + small + 1, n - small - 1);
        n = small;
    }

    insertion (a, n);
}

int
main (void)
{
    uint32_t *a = malloc (N * sizeof *a);
    uint32_t x = 1;
    uint64_t before = 0, after = 0;

    if (!a)
        return 1;

    for (size_t i = 0; i < N; i++)
    {
        x ^= x << 13;
        x ^= x >> 17;
        x ^= x << 5;
        a[i] = x;
        before += x;
    }

    sort (a, N);

    for (size_t i = 0; i < N; i++)
    {
        after += a[i];

        if (i > 0 && a[i - 1] > a[i])
            return 1;
    }

    free (a);

    return before != after;
}
