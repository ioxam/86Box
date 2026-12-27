#ifndef _DYNAREC_VALIDATE_H_
#define _DYNAREC_VALIDATE_H_

#include <stddef.h>
#include <stdint.h>

/* The FPU modes a case runs in: the default double-based x87
   (fpu_softfloat = 0) and the softfloat x87 (--softfloat). 0 means both. */
#define VALIDATE_MODE_LEGACY 1
#define VALIDATE_MODE_SF     2
#define VALIDATE_MODE_BOTH   (VALIDATE_MODE_LEGACY | VALIDATE_MODE_SF)

typedef struct validate_case_t {
    const char *name;
    const char *cpu_family;
    void (*setup)(void);
    uint32_t out_phys;
    uint32_t out_len;
    int      check_fpu;
    int      check_mmx;
    uint64_t max_cycles;
    int      modes;
    /* Extra semantic checks on the output window of each side: the number
       of failures (reported), 0 when all is well */
    int (*post_check)(const struct validate_case_t *tc, const char *side, const uint8_t *mem);
    /* What the window's byte at off holds, for a mismatch report */
    void (*describe)(uint32_t off, char *buf, size_t n);
} validate_case_t;

extern const validate_case_t g_validate_cases_sf[];
extern const size_t          g_validate_cases_sf_count;

extern int harness_softfloat;

#endif /* _DYNAREC_VALIDATE_H_ */
