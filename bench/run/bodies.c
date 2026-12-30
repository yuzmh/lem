#include <math.h>
typedef struct { double x, y, z, vx, vy, vz, mass; } body;
static void step(body b[5], double dt) {
    for (int i = 0; i < 5; i++)
        for (int j = i + 1; j < 5; j++) {
            double dx = b[i].x - b[j].x, dy = b[i].y - b[j].y, dz = b[i].z - b[j].z;
            double d2 = dx * dx + dy * dy + dz * dz, mag = dt / (d2 * sqrt(d2));
            double mi = b[i].mass * mag, mj = b[j].mass * mag;
            b[i].vx -= dx * mj; b[i].vy -= dy * mj; b[i].vz -= dz * mj;
            b[j].vx += dx * mi; b[j].vy += dy * mi; b[j].vz += dz * mi;
        }
    for (int i = 0; i < 5; i++) { b[i].x += dt * b[i].vx; b[i].y += dt * b[i].vy; b[i].z += dt * b[i].vz; }
}
int main(void) {
    body b[5] = { { .mass = 39 } };
    for (int i = 1; i < 5; i++) b[i] = (body){ 5.0 * i, 1.0 - i, 0.1 * i, 0.6, 2.8 / i, 0.02, 0.03 / i };
    for (int i = 0; i < 5000000; i++) step(b, 0.001);
    return !(b[0].x == b[0].x);
}
