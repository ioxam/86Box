/* softfloat_roundPackToExtF80 for a result whose exponent is in range
   (1 to 7FFDh), inline in the arithmetic that calls it. It is that
   function's own path for such a result, step for step; a result that may
   underflow or overflow goes to the function. */
#ifndef _S_ROUNDPACKTOEXTF80_FAST_H_
#define _S_ROUNDPACKTOEXTF80_FAST_H_

#include <stdint.h>
#include "internals.h"
#include "softfloat.h"

static inline extFloat80_t
softfloat_roundPackToExtF80_fast(bool sign, int32_t exp, uint64_t sig, uint64_t sigExtra,
                                 uint8_t roundingPrecision, struct softfloat_status_t *status)
{
    extFloat80_t z;
    uint8_t      roundingMode;
    bool         roundNearEven;
    uint64_t     sigExact;

    if ((uint32_t) (exp - 1) >= 0x7FFD)
        return softfloat_roundPackToExtF80(sign, exp, sig, sigExtra, roundingPrecision, status);

    roundingMode  = softfloat_getRoundingMode(status);
    roundNearEven = (roundingMode == softfloat_round_near_even);
    if ((roundingPrecision == 64) || (roundingPrecision == 32)) {
        uint64_t roundIncrement, roundMask, roundBits;
        if (roundingPrecision == 64) {
            roundIncrement = UINT64_C(0x0000000000000400);
            roundMask      = UINT64_C(0x00000000000007FF);
        } else {
            roundIncrement = UINT64_C(0x0000008000000000);
            roundMask      = UINT64_C(0x000000FFFFFFFFFF);
        }
        sig |= (sigExtra != 0);
        if (!roundNearEven && (roundingMode != softfloat_round_near_maxMag))
            roundIncrement = (roundingMode == (sign ? softfloat_round_min : softfloat_round_max)) ? roundMask : 0;
        roundBits = sig & roundMask;
        sigExact  = sig;
        sig       = (uint64_t) (sig + roundIncrement);
        if (sig < roundIncrement) {
            ++exp;
            sig = UINT64_C(0x8000000000000000);
            sigExact >>= 1;
        }
        roundIncrement = roundMask + 1;
        if (roundNearEven && (roundBits << 1 == roundIncrement))
            roundMask |= roundIncrement;
        sig &= ~roundMask;
        if (roundBits) {
            softfloat_raiseFlags(status, softfloat_flag_inexact);
            if (sig > sigExact)
                softfloat_setRoundingUp(status);
        }
    } else {
        bool doIncrement = (UINT64_C(0x8000000000000000) <= sigExtra);
        if (!roundNearEven && (roundingMode != softfloat_round_near_maxMag))
            doIncrement = (roundingMode == (sign ? softfloat_round_min : softfloat_round_max)) && sigExtra;
        if (sigExtra)
            softfloat_raiseFlags(status, softfloat_flag_inexact);
        if (doIncrement) {
            sigExact = sig;
            ++sig;
            if (!sig) {
                ++exp;
                sig = UINT64_C(0x8000000000000000);
                sigExact >>= 1;
            } else
                sig &= ~(uint64_t) (!(sigExtra & UINT64_C(0x7FFFFFFFFFFFFFFF)) & roundNearEven);
            if (sig > sigExact)
                softfloat_setRoundingUp(status);
        } else if (!sig)
            exp = 0;
    }
    z.signExp = packToExtF80UI64(sign, exp);
    z.signif  = sig;
    return z;
}

#endif
