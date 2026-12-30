// Multiplies 512 by 512 matrices of f64 ten times: a loop that can use vectors.
#include <stdlib.h>

enum
{
    N = 512
};

typedef double row[N];

static void
multiply (const row *restrict a, const row *restrict b, row *restrict c)
{
    for (int i = 0; i < N; i++)
        for (int k = 0; k < N; k++)
        {
            double x = a[i][k];

            for (int j = 0; j < N; j++)
                c[i][j] += x * b[k][j];
        }
}

int
main (void)
{
    row *a = malloc (N * sizeof (row));
    row *b = malloc (N * sizeof (row));
    row *c = calloc (N, sizeof (row));

    if (!a || !b || !c)
        return 1;

    for (int i = 0; i < N; i++)
        for (int j = 0; j < N; j++)
        {
            a[i][j] = (i + j) % 7;
            b[i][j] = (i * 3 + j) % 5;
        }

    for (int i = 0; i < 10; i++)
        multiply (a, b, c);

    double sum = 0;

    for (int i = 0; i < N; i++)
        for (int j = 0; j < N; j++)
            sum += c[i][j];

    free (a);
    free (b);
    free (c);

    return sum != 8053032910.0;
}
