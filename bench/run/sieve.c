#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
static uint64_t sieve(uint8_t *a, size_t n) {
    uint64_t count = 0;
    for (size_t i = 0; i < n; i++) a[i] = 1;
    for (size_t i = 2; i < n; i++)
        if (a[i] == 1) {
            count++;
            for (size_t k = i * i; k < n; k += i) a[k] = 0;
        }
    return count;
}
int main(void) { size_t n = 40000000; return sieve(malloc(n), n) != 2433654; }
