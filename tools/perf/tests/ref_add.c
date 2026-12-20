#include <fenv.h>
#pragma STDC FENV_ACCESS ON
static const int modes[4] = { FE_TONEAREST, FE_DOWNWARD, FE_UPWARD, FE_TOWARDZERO };
double ref_add(double a, double b, int rc) {
    fesetround(modes[rc]);
    volatile double s = a + b;
    fesetround(FE_TONEAREST);
    return s;
}
