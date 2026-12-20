#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <math.h>
#include "x87_add_rc.h"
double ref_add(double a, double b, int rc);
static uint64_t st = 0x9e3779b97f4a7c15ull;
static uint64_t rnd(void) { st ^= st << 13; st ^= st >> 7; st ^= st << 17; return st; }
static double d(uint64_t u) { double x; memcpy(&x, &u, 8); return x; }
static uint64_t u(double x) { uint64_t v; memcpy(&v, &x, 8); return v; }
static double pick(void) {
    uint64_t r = rnd();
    switch (r % 8) {
    case 0: return d(rnd());                                          /* any bits: nan, inf, denormals */
    case 1: return d(rnd() & 0x800fffffffffffffull);                  /* denormals and zeros */
    case 2: { static const double sp[] = {0.0, -0.0, INFINITY, -INFINITY, NAN, DBL_MAX, -DBL_MAX, DBL_MIN, DBL_TRUE_MIN, 1.0, -1.0};
              return sp[rnd() % 11]; }
    case 3: return d((rnd() & 0x800fffffffffffffull) | ((uint64_t)(0x7fd + rnd() % 3) << 52)); /* near overflow */
    default: return ldexp((double)(int64_t)rnd() / 9.2e18, (int)(rnd() % 200) - 100);
    }
}
int main(int argc, char **argv) {
    long n = argc > 1 ? atol(argv[1]) : 50000000, bad = 0;
    for (long i = 0; i < n; i++) {
        double a = pick(), b;
        uint64_t r = rnd();
        if (r % 4 == 0) b = -a * (1.0 + ldexp((double)(int)(rnd() % 64) - 32, -52)); /* cancellation */
        else if (r % 4 == 1) b = ldexp(a, -(int)(rnd() % 60));                       /* tiny addend */
        else b = pick();
        for (int rc = 0; rc < 4; rc++) {
            double x = x87_add_rc(a, b, rc), y = ref_add(a, b, rc);
            if (isnan(x) && isnan(y)) continue;
            if (u(x) != u(y)) {
                if (bad++ < 10) printf("MISMATCH rc=%d a=%a b=%a got %a want %a\n", rc, a, b, x, y);
            }
        }
    }
    printf("%ld pairs x 4 modes, %ld mismatches\n", n, bad);
    return bad != 0;
}
