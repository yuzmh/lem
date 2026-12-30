// Counts the primes below 30 million with one byte for each number.
#include <math.h>
#include <stdlib.h>
#include <string.h>

enum
{
    N = 30000000
};

static size_t
sieve (unsigned char *a, size_t n)
{
    size_t count = 0;

    memset (a, 1, n);

    for (size_t i = 2; i * i < n; i++)
        if (a[i])
            for (size_t k = i * i; k < n; k += i)
                a[k] = 0;

    for (size_t i = 2; i < n; i++)
        count += a[i];

    return count;
}

int
main (void)
{
    unsigned char *a = malloc (N);
    int wrong = !a || sieve (a, N) != 1857859;

    free (a);

    return wrong;
}
