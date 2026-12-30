// Moves five bodies for 5 million steps: f64 arithmetic on an array of structs.
#include <math.h>

typedef struct
{
    double x, y, z, vx, vy, vz, mass;
} body;

static void
step (body b[5], double dt)
{
    for (int i = 0; i < 5; i++)
        for (int j = i + 1; j < 5; j++)
        {
            double dx = b[i].x - b[j].x;
            double dy = b[i].y - b[j].y;
            double dz = b[i].z - b[j].z;
            double d2 = dx * dx + dy * dy + dz * dz;
            double mag = dt / (d2 * sqrt (d2));
            double mi = b[i].mass * mag;
            double mj = b[j].mass * mag;

            b[i].vx -= dx * mj;
            b[i].vy -= dy * mj;
            b[i].vz -= dz * mj;
            b[j].vx += dx * mi;
            b[j].vy += dy * mi;
            b[j].vz += dz * mi;
        }

    for (int i = 0; i < 5; i++)
    {
        b[i].x += dt * b[i].vx;
        b[i].y += dt * b[i].vy;
        b[i].z += dt * b[i].vz;
    }
}

static double
energy (const body b[5])
{
    double e = 0;

    for (int i = 0; i < 5; i++)
    {
        e += 0.5 * b[i].mass
             * (b[i].vx * b[i].vx + b[i].vy * b[i].vy + b[i].vz * b[i].vz);

        for (int j = i + 1; j < 5; j++)
        {
            double dx = b[i].x - b[j].x;
            double dy = b[i].y - b[j].y;
            double dz = b[i].z - b[j].z;

            e -= b[i].mass * b[j].mass / sqrt (dx * dx + dy * dy + dz * dz);
        }
    }

    return e;
}

int
main (void)
{
    body b[5] = { { .mass = 39 } };

    for (int i = 1; i < 5; i++)
    {
        double f = i;

        b[i] = (body){ 5 * f, 1 - f, 0.1 * f, 0.6, 2.8 / f, 0.02, 0.03 / f };
    }

    double before = energy (b);

    for (int i = 0; i < 5000000; i++)
        step (b, 0.001);

    return !(fabs (energy (b) - before) < 1e-3 * fabs (before));
}
