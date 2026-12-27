/*
 * CPU validation suite for the x86-64 dynamic recompiler.
 *
 * Every test runs identical guest machine code on BOTH 86Box's reference
 * interpreter (cpu_force_interpreter = 1) and the x86-64 dynarec
 * (cpu_force_interpreter = 0), verifying bit-for-bit agreement of GPRs,
 * EFLAGS, EIP, x87 ST/NPXC/NPXS, MMX/3DNow! registers, and guest RAM output.
 *
 * Covers: Real mode, 16-bit PM, 32-bit PM, V86 mode, high-byte (AH/BH/CH/DH)
 * registers, exhaustive ALU flags, x87 rounding/_ftol/FDIV/NaN/overflow,
 * MMX & AMD K6-2 3DNow!, PMADDWD edge cases against computed results, SMC,
 * paging #PF flag preservation, and #GP/#UD faults.
 */
#include <math.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <86box/86box.h>
#include <86box/mem.h>
#include <86box/timer.h>
#include "cpu.h"
#include "dynarec_harness.h"
#include "dynarec_timing_cases.h"
#include "dynarec_validate.h"

extern uint32_t mem_size;
extern uint64_t tsc;
extern int      cpu_dyn_accurate_fpu_env;
extern uint64_t harness_max_cycles;

/* --------------------------------------------------------------------------
 * 1. Real mode: 16-bit & 8-bit ALU, high-byte ops, shifts, flags, loop
 * -------------------------------------------------------------------------- */
static void
setup_real_alu_flags(void)
{
    harness_setup_real_mode(0x0100, 0x0000, 0x0200, 0x0300, 0x1000);
    x86_buf_t b;
    xb_init(&b, harness_ram_ptr(0x01000), 0x0000, 4096);

    /* AX = 0x1234, BX = 0x5678, CX = 256, DX = 0x9ABC, DI = 0 (out at DS:0 = 0x2000) */
    xb_u8(&b, 0xb8); xb_u16(&b, 0x1234); /* MOV AX, 0x1234 */
    xb_u8(&b, 0xbb); xb_u16(&b, 0x5678); /* MOV BX, 0x5678 */
    xb_u8(&b, 0xb9); xb_u16(&b, 256);    /* MOV CX, 256 */
    xb_u8(&b, 0xba); xb_u16(&b, 0x9abc); /* MOV DX, 0x9abc */
    xb_u8(&b, 0xbf); xb_u16(&b, 0x0000); /* MOV DI, 0 */

    uint32_t loop_top = xb_here(&b);
    xb_u8(&b, 0x00); xb_u8(&b, 0xdc); /* ADD AH, BL */
    xb_u8(&b, 0x28); xb_u8(&b, 0xee); /* SUB DH, CH */
    xb_u8(&b, 0x30); xb_u8(&b, 0xc7); /* XOR BH, AL */
    xb_u8(&b, 0x01); xb_u8(&b, 0xd8); /* ADD AX, BX */
    xb_u8(&b, 0x11); xb_u8(&b, 0xc2); /* ADC DX, AX */
    xb_u8(&b, 0xd1); xb_u8(&b, 0xc3); /* ROL BX, 1 */
    xb_u8(&b, 0x39); xb_u8(&b, 0xd0); /* CMP AX, DX */
    xb_u8(&b, 0x73); xb_u8(&b, 0x02); /* JAE +2 */
    xb_u8(&b, 0x31); xb_u8(&b, 0xc3); /* XOR BX, AX */
    xb_u8(&b, 0x49);                  /* DEC CX */
    xb_u8(&b, 0x75);
    uint32_t jnz_disp = xb_here(&b);
    xb_u8(&b, 0x00);
    xb_patch_rel8(&b, jnz_disp, loop_top);

    /* Store AX, BX, DX, FLAGS to DS:0..7 */
    xb_u8(&b, 0x89); xb_u8(&b, 0x05); /* MOV [DI], AX */
    xb_u8(&b, 0x89); xb_u8(&b, 0x5d); xb_u8(&b, 0x02); /* MOV [DI+2], BX */
    xb_u8(&b, 0x89); xb_u8(&b, 0x55); xb_u8(&b, 0x04); /* MOV [DI+4], DX */
    xb_u8(&b, 0x9c);                  /* PUSHF */
    xb_u8(&b, 0x8f); xb_u8(&b, 0x45); xb_u8(&b, 0x06); /* POP word [DI+6] */
    xb_exit(&b, 0);
}

/* --------------------------------------------------------------------------
 * 2. 16-bit Protected Mode: non-zero segment bases, call/ret, memory loop
 * -------------------------------------------------------------------------- */
static void
setup_pm16_seg_branch(void)
{
    harness_setup_pm16(0x00001000u, 0x00010000u, 0x00020000u, 0x00030000u, 0x0000, 0x1000);
    x86_buf_t b;
    xb_init(&b, harness_ram_ptr(0x00010000u), 0x0000, 4096);

    /* Fill 32 words at DS:0 and sum via 16-bit CALL/RET helper */
    xb_u8(&b, 0x31); xb_u8(&b, 0xf6); /* XOR SI, SI */
    xb_u8(&b, 0xb9); xb_u16(&b, 64);  /* MOV CX, 64 */
    xb_u8(&b, 0xb8); xb_u16(&b, 0x1357); /* MOV AX, 0x1357 */
    uint32_t l1 = xb_here(&b);
    xb_u8(&b, 0x89); xb_u8(&b, 0x04); /* MOV [SI], AX */
    xb_u8(&b, 0x05); xb_u16(&b, 0x0713); /* ADD AX, 0x0713 */
    xb_u8(&b, 0x83); xb_u8(&b, 0xc6); xb_u8(&b, 0x02); /* ADD SI, 2 */
    xb_u8(&b, 0x49);                  /* DEC CX */
    xb_u8(&b, 0x75);
    uint32_t j1 = xb_here(&b);
    xb_u8(&b, 0x00);
    xb_patch_rel8(&b, j1, l1);

    /* Sum via CALL helper */
    xb_u8(&b, 0x31); xb_u8(&b, 0xf6); /* XOR SI, SI */
    xb_u8(&b, 0x31); xb_u8(&b, 0xc0); /* XOR AX, AX */
    xb_u8(&b, 0xb9); xb_u16(&b, 64);  /* MOV CX, 64 */
    uint32_t l2 = xb_here(&b);
    xb_u8(&b, 0xe8);
    uint32_t call_disp = xb_here(&b);
    xb_u16(&b, 0);
    xb_u8(&b, 0x83); xb_u8(&b, 0xc6); xb_u8(&b, 0x02); /* ADD SI, 2 */
    xb_u8(&b, 0x49);
    xb_u8(&b, 0x75);
    uint32_t j2 = xb_here(&b);
    xb_u8(&b, 0x00);
    xb_patch_rel8(&b, j2, l2);

    xb_u8(&b, 0x89); xb_u8(&b, 0x06); xb_u16(&b, 0x0000); /* MOV [0], AX */
    xb_exit(&b, 0);

    /* Helper: ADD AX, [SI]; ROL AX, 3; RET */
    uint32_t helper = xb_here(&b);
    xb_patch_rel16(&b, call_disp, helper);
    xb_u8(&b, 0x03); xb_u8(&b, 0x04); /* ADD AX, [SI] */
    xb_u8(&b, 0xc1); xb_u8(&b, 0xc0); xb_u8(&b, 0x03); /* ROL AX, 3 */
    xb_u8(&b, 0xc3); /* RET */
}

/* --------------------------------------------------------------------------
 * 3. 32-bit PM: high-byte registers (AH/BH/CH/DH), IMUL mem, partial 8/16 writes
 * -------------------------------------------------------------------------- */
static void
setup_pm32_highbyte_alu(void)
{
    harness_setup_pm32(0x00001000u, 0x00100000u, 0x00180000u, 0, 0, 0);
    harness_mem_w32(0x00200000u, 0x00010003u);
    harness_mem_w32(0x00200004u, 0x76543210u);

    x86_buf_t b;
    xb_init(&b, harness_ram_ptr(0x00100000u), 0x00100000u, 4096);

    xb_u8(&b, 0xb8); xb_u32(&b, 0x11223344u); /* MOV EAX, 0x11223344 */
    xb_u8(&b, 0xbb); xb_u32(&b, 0x55667788u); /* MOV EBX, 0x55667788 */
    xb_u8(&b, 0xb9); xb_u32(&b, 0x99aabbccu); /* MOV ECX, 0x99aabbcc */
    xb_u8(&b, 0xba); xb_u32(&b, 0xddeeff11u); /* MOV EDX, 0xddeeff11 */
    xb_u8(&b, 0xbe); xb_u32(&b, 200u);        /* MOV ESI, 200 */
    xb_u8(&b, 0xbf); xb_u32(&b, 0x00200000u); /* MOV EDI, 0x200000 */

    uint32_t top = xb_here(&b);
    xb_u8(&b, 0x00); xb_u8(&b, 0xdc); /* ADD AH, BL */
    xb_u8(&b, 0x88); xb_u8(&b, 0xf5); /* MOV CH, DH */
    xb_u8(&b, 0x38); xb_u8(&b, 0xf8); /* CMP AL, BH */
    xb_u8(&b, 0x76); xb_u8(&b, 0x02); /* JBE +2 */
    xb_u8(&b, 0x28); xb_u8(&b, 0xcf); /* SUB BH, CL */
    xb_u8(&b, 0xd2); xb_u8(&b, 0xc6); /* ROL DH, CL */
    xb_u8(&b, 0x30); xb_u8(&b, 0xc5); /* XOR CH, AL */
    xb_u8(&b, 0x08); xb_u8(&b, 0xf4); /* OR  AH, DH */
    xb_u8(&b, 0x20); xb_u8(&b, 0xdd); /* AND CH, BL */
    /* IMUL EAX, dword [EDI] (exercises UOP_MEM_LOAD_REG_EA!) */
    xb_u8(&b, 0x0f); xb_u8(&b, 0xaf); xb_u8(&b, 0x07);
    /* 16-bit partial write: MOV BX, [EDI+4]; ADD AX, BX */
    xb_u8(&b, 0x66); xb_u8(&b, 0x8b); xb_u8(&b, 0x5f); xb_u8(&b, 0x04);
    xb_u8(&b, 0x66); xb_u8(&b, 0x01); xb_u8(&b, 0xd8);
    /* Store mixed bytes back */
    xb_u8(&b, 0x88); xb_u8(&b, 0x67); xb_u8(&b, 0x08); /* MOV [EDI+8], AH */
    xb_u8(&b, 0x88); xb_u8(&b, 0x77); xb_u8(&b, 0x09); /* MOV [EDI+9], DH */
    xb_u8(&b, 0x89); xb_u8(&b, 0x47); xb_u8(&b, 0x0c); /* MOV [EDI+12], EAX */
    xb_u8(&b, 0x4e);                                   /* DEC ESI */
    xb_u8(&b, 0x75);
    uint32_t j = xb_here(&b);
    xb_u8(&b, 0x00);
    xb_patch_rel8(&b, j, top);

    xb_u8(&b, 0x89); xb_u8(&b, 0x47); xb_u8(&b, 0x10); /* [EDI+16] = EAX */
    xb_u8(&b, 0x89); xb_u8(&b, 0x5f); xb_u8(&b, 0x14); /* [EDI+20] = EBX */
    xb_u8(&b, 0x89); xb_u8(&b, 0x4f); xb_u8(&b, 0x18); /* [EDI+24] = ECX */
    xb_u8(&b, 0x89); xb_u8(&b, 0x57); xb_u8(&b, 0x1c); /* [EDI+28] = EDX */
    xb_exit(&b, 0);
}

/* --------------------------------------------------------------------------
 * 4. 32-bit PM: Exhaustive ALU flags (CF/PF/AF/ZF/SF/OF) & Jcc/SETcc
 * -------------------------------------------------------------------------- */
static void
setup_pm32_flags_exhaustive(void)
{
    harness_setup_pm32(0x00001000u, 0x00100000u, 0x00180000u, 0, 0, 0);
    x86_buf_t b;
    xb_init(&b, harness_ram_ptr(0x00100000u), 0x00100000u, 4096);

    xb_u8(&b, 0xbf); xb_u32(&b, 0x00200000u); /* MOV EDI, out */
    xb_u8(&b, 0xb8); xb_u32(&b, 0x7fffffffu); /* EAX */
    xb_u8(&b, 0xbb); xb_u32(&b, 0x00000001u); /* EBX */
    xb_u8(&b, 0xb9); xb_u32(&b, 128u);        /* ECX = loop count */
    xb_u8(&b, 0x31); xb_u8(&b, 0xf6);         /* ESI = flags hash */

    uint32_t top = xb_here(&b);
    /* ADD -> record EFLAGS (masked to CF|PF|AF|ZF|SF|OF = 0x8D5) */
    xb_u8(&b, 0x01); xb_u8(&b, 0xd8);         /* ADD EAX, EBX */
    xb_u8(&b, 0x9c); xb_u8(&b, 0x5a);         /* PUSHFD; POP EDX */
    xb_u8(&b, 0x81); xb_u8(&b, 0xe2); xb_u32(&b, 0x8d5u);
    xb_u8(&b, 0xc1); xb_u8(&b, 0xc6); xb_u8(&b, 0x05); /* ROL ESI, 5 */
    xb_u8(&b, 0x31); xb_u8(&b, 0xd6);         /* XOR ESI, EDX */

    /* SUB + Jcc/SETcc */
    xb_u8(&b, 0x29); xb_u8(&b, 0xc3);         /* SUB EBX, EAX */
    xb_u8(&b, 0x0f); xb_u8(&b, 0x9c); xb_u8(&b, 0xc2); /* SETL DL */
    xb_u8(&b, 0x0f); xb_u8(&b, 0x90); xb_u8(&b, 0xc6); /* SETO DH */
    xb_u8(&b, 0x31); xb_u8(&b, 0xd6);         /* XOR ESI, EDX */

    /* INC (must preserve CF!) */
    xb_u8(&b, 0xf9);                          /* STC */
    xb_u8(&b, 0x40);                          /* INC EAX */
    xb_u8(&b, 0x9c); xb_u8(&b, 0x5a);         /* PUSHFD; POP EDX */
    xb_u8(&b, 0x81); xb_u8(&b, 0xe2); xb_u32(&b, 0x8d5u);
    xb_u8(&b, 0x01); xb_u8(&b, 0xd6);         /* ADD ESI, EDX */

    /* DEC (preserve CF=0) */
    xb_u8(&b, 0xf8);                          /* CLC */
    xb_u8(&b, 0x4b);                          /* DEC EBX */
    xb_u8(&b, 0x9c); xb_u8(&b, 0x5a);
    xb_u8(&b, 0x81); xb_u8(&b, 0xe2); xb_u32(&b, 0x8d5u);
    xb_u8(&b, 0x31); xb_u8(&b, 0xd6);

    /* TEST + Jcc chain */
    xb_u8(&b, 0x85); xb_u8(&b, 0xc3);         /* TEST EBX, EAX */
    xb_u8(&b, 0x74); xb_u8(&b, 0x03);         /* JZ +3 */
    xb_u8(&b, 0x83); xb_u8(&b, 0xf6); xb_u8(&b, 0x3d); /* XOR ESI, 0x3d */
    xb_u8(&b, 0x79); xb_u8(&b, 0x03);         /* JNS +3 */
    xb_u8(&b, 0x83); xb_u8(&b, 0xc6); xb_u8(&b, 0x17); /* ADD ESI, 0x17 */

    /* 8-bit NEG & ADC */
    xb_u8(&b, 0xf6); xb_u8(&b, 0xd8);         /* NEG AL */
    xb_u8(&b, 0x10); xb_u8(&b, 0xc3);         /* ADC BL, AL */
    xb_u8(&b, 0x9c); xb_u8(&b, 0x5a);
    xb_u8(&b, 0x81); xb_u8(&b, 0xe2); xb_u32(&b, 0x8d5u);
    xb_u8(&b, 0x31); xb_u8(&b, 0xd6);

    /* Shift by CL (including CL & 31 == 0 edge case!) */
    xb_u8(&b, 0xd3); xb_u8(&b, 0xe0);         /* SHL EAX, CL */
    xb_u8(&b, 0x9c); xb_u8(&b, 0x5a);
    xb_u8(&b, 0x81); xb_u8(&b, 0xe2); xb_u32(&b, 0x8c5u); /* exclude undefined AF on shift */
    xb_u8(&b, 0x31); xb_u8(&b, 0xd6);

    xb_u8(&b, 0x05); xb_u32(&b, 0x9e3779b9u); /* ADD EAX, golden ratio */
    xb_u8(&b, 0x49);                          /* DEC ECX */
    xb_u8(&b, 0x75);
    uint32_t j = xb_here(&b);
    xb_u8(&b, 0x00);
    xb_patch_rel8(&b, j, top);

    xb_u8(&b, 0x89); xb_u8(&b, 0x37);         /* MOV [EDI], ESI */
    xb_u8(&b, 0x89); xb_u8(&b, 0x47); xb_u8(&b, 0x04);
    xb_u8(&b, 0x89); xb_u8(&b, 0x5f); xb_u8(&b, 0x08);
    xb_exit(&b, 0);
}

/* --------------------------------------------------------------------------
 * 5. 32-bit PM: x87 FPU (rounding modes, _ftol, FDIV, FABS, FCHS, FCOM, NaN/ovf)
 * -------------------------------------------------------------------------- */
static void
setup_pm32_x87_fpu(void)
{
    harness_setup_pm32(0x00001000u, 0x00100000u, 0x00180000u, 0, 0, 0);

    /* Inputs at 0x200000 */
    double vals[6] = { 13.75, -4.6, 3.25, 1e12, NAN, 2.5 };
    memcpy(harness_ram_ptr(0x00200000u), vals, sizeof(vals));
    /* FPU control words at 0x200040: nearest, floor, ceil, trunc */
    harness_mem_w16(0x00200040u, 0x037fu); /* RC = 00 nearest */
    harness_mem_w16(0x00200042u, 0x077fu); /* RC = 01 floor (-inf) */
    harness_mem_w16(0x00200044u, 0x0b7fu); /* RC = 10 ceil (+inf) */
    harness_mem_w16(0x00200046u, 0x0f7fu); /* RC = 11 trunc (toward 0) */

    x86_buf_t b;
    xb_init(&b, harness_ram_ptr(0x00100000u), 0x00100000u, 4096);
    xb_u8(&b, 0xbf); xb_u32(&b, 0x00200000u); /* EDI = 0x200000 */

    /* Test all 4 rounding modes on FISTP dword [EDI + 0x80 + i*4] */
    for (int m = 0; m < 4; m++) {
        xb_u8(&b, 0xd9); xb_u8(&b, 0x6f); xb_u8(&b, (uint8_t) (0x40 + m * 2)); /* FLDCW [EDI+0x40+2m] */
        xb_u8(&b, 0xdd); xb_u8(&b, 0x07);                                       /* FLD qword [EDI+0] (13.75) */
        xb_u8(&b, 0xdb); xb_u8(&b, 0x9f); xb_u32(&b, 0x80u + (uint32_t) m * 8u); /* FISTP dword [EDI+0x80+8m] */
        xb_u8(&b, 0xdd); xb_u8(&b, 0x47); xb_u8(&b, 0x08);                      /* FLD qword [EDI+8] (-4.6) */
        xb_u8(&b, 0xdb); xb_u8(&b, 0x9f); xb_u32(&b, 0x84u + (uint32_t) m * 8u); /* FISTP dword [EDI+0x84+8m] */
    }
    /* Restore round-to-nearest */
    xb_u8(&b, 0xd9); xb_u8(&b, 0x6f); xb_u8(&b, 0x40);

    /* Overflow (1e12) and NaN FISTP -> must yield 0x80000000 */
    xb_u8(&b, 0xdd); xb_u8(&b, 0x47); xb_u8(&b, 0x18); /* FLD qword [EDI+24] (1e12) */
    xb_u8(&b, 0xdb); xb_u8(&b, 0x9f); xb_u32(&b, 0xa0u); /* FISTP dword [EDI+0xa0] */
    xb_u8(&b, 0xdd); xb_u8(&b, 0x47); xb_u8(&b, 0x20); /* FLD qword [EDI+32] (NaN) */
    xb_u8(&b, 0xdb); xb_u8(&b, 0x9f); xb_u32(&b, 0xa4u); /* FISTP dword [EDI+0xa4] */

    /* FDIV + FABS + FCHS + FCOM + FNSTSW loop */
    xb_u8(&b, 0xdd); xb_u8(&b, 0x07);                  /* FLD qword [EDI+0] (13.75) */
    xb_u8(&b, 0xdc); xb_u8(&b, 0x77); xb_u8(&b, 0x10); /* FDIV qword [EDI+16] (3.25) */
    xb_u8(&b, 0xd9); xb_u8(&b, 0xe0);                  /* FCHS */
    xb_u8(&b, 0xd9); xb_u8(&b, 0xe1);                  /* FABS */
    xb_u8(&b, 0xdc); xb_u8(&b, 0x57); xb_u8(&b, 0x28); /* FCOM qword [EDI+40] (2.5) */
    xb_u8(&b, 0xdf); xb_u8(&b, 0xe0);                  /* FNSTSW AX */
    xb_u8(&b, 0x66); xb_u8(&b, 0x89); xb_u8(&b, 0x87); xb_u32(&b, 0xa8u); /* MOV [EDI+0xa8], AX */
    xb_u8(&b, 0xdd); xb_u8(&b, 0x9f); xb_u32(&b, 0xb0u); /* FSTP qword [EDI+0xb0] */

    xb_exit(&b, 0);
}

/* --------------------------------------------------------------------------
 * 6. 32-bit PM on AMD K6-2: MMX + 3DNow! (PFADD/PFSUB/PFMUL/PF2ID/PI2FD/FEMMS)
 * -------------------------------------------------------------------------- */
static void
setup_pm32_mmx_3dnow(void)
{
    harness_setup_pm32(0x00001000u, 0x00100000u, 0x00180000u, 0, 0, 0);

    float fa[2] = { 3.5f, -7.25f };
    float fb[2] = { 2.25f, 4.5f };
    int32_t ia[2] = { 17, -29 };
    uint16_t mw1[4] = { 100, 200, 300, 400 };
    uint16_t mw2[4] = { 3, 5, 7, 11 };

    memcpy(harness_ram_ptr(0x00200000u), fa, 8);
    memcpy(harness_ram_ptr(0x00200008u), fb, 8);
    memcpy(harness_ram_ptr(0x00200010u), ia, 8);
    memcpy(harness_ram_ptr(0x00200018u), mw1, 8);
    memcpy(harness_ram_ptr(0x00200020u), mw2, 8);

    x86_buf_t b;
    xb_init(&b, harness_ram_ptr(0x00100000u), 0x00100000u, 4096);
    xb_u8(&b, 0xbf); xb_u32(&b, 0x00200000u); /* EDI = 0x200000 */

    /* 3DNow!: MM0 = fa, MM1 = fb */
    xb_u8(&b, 0x0f); xb_u8(&b, 0x6f); xb_u8(&b, 0x07); /* MOVQ MM0, [EDI] */
    xb_u8(&b, 0x0f); xb_u8(&b, 0x6f); xb_u8(&b, 0x4f); xb_u8(&b, 0x08); /* MOVQ MM1, [EDI+8] */
    xb_u8(&b, 0x0f); xb_u8(&b, 0x0f); xb_u8(&b, 0xc1); xb_u8(&b, 0xb4); /* PFMUL MM0, MM1 */
    xb_u8(&b, 0x0f); xb_u8(&b, 0x0f); xb_u8(&b, 0xc1); xb_u8(&b, 0x9e); /* PFADD MM0, MM1 */
    xb_u8(&b, 0x0f); xb_u8(&b, 0x7f); xb_u8(&b, 0x47); xb_u8(&b, 0x40); /* MOVQ [EDI+0x40], MM0 */
    xb_u8(&b, 0x0f); xb_u8(&b, 0x0f); xb_u8(&b, 0xd0); xb_u8(&b, 0x1d); /* PF2ID MM2, MM0 */
    xb_u8(&b, 0x0f); xb_u8(&b, 0x7f); xb_u8(&b, 0x57); xb_u8(&b, 0x48); /* MOVQ [EDI+0x48], MM2 */
    xb_u8(&b, 0x0f); xb_u8(&b, 0x6f); xb_u8(&b, 0x5f); xb_u8(&b, 0x10); /* MOVQ MM3, [EDI+0x10] */
    xb_u8(&b, 0x0f); xb_u8(&b, 0x0f); xb_u8(&b, 0xdb); xb_u8(&b, 0x0d); /* PI2FD MM3, MM3 */
    xb_u8(&b, 0x0f); xb_u8(&b, 0x0f); xb_u8(&b, 0xd8); xb_u8(&b, 0x9a); /* PFSUB MM3, MM0 */
    xb_u8(&b, 0x0f); xb_u8(&b, 0x7f); xb_u8(&b, 0x5f); xb_u8(&b, 0x50); /* MOVQ [EDI+0x50], MM3 */

    /* MMX integer ops */
    xb_u8(&b, 0x0f); xb_u8(&b, 0x6f); xb_u8(&b, 0x67); xb_u8(&b, 0x18); /* MOVQ MM4, [EDI+0x18] */
    xb_u8(&b, 0x0f); xb_u8(&b, 0x6f); xb_u8(&b, 0x6f); xb_u8(&b, 0x20); /* MOVQ MM5, [EDI+0x20] */
    xb_u8(&b, 0x0f); xb_u8(&b, 0xf5); xb_u8(&b, 0xe5);                  /* PMADDWD MM4, MM5 */
    xb_u8(&b, 0x0f); xb_u8(&b, 0x7f); xb_u8(&b, 0x67); xb_u8(&b, 0x58); /* MOVQ [EDI+0x58], MM4 */
    xb_u8(&b, 0x0f); xb_u8(&b, 0x0e);                                   /* FEMMS */
    xb_exit(&b, 0);
}

/* --------------------------------------------------------------------------
 * 6b. 32-bit PM with paging on AMD K6-2: PMADDWD edge cases
 *
 * An unrolled loop (two copies of the body per iteration, eight data sets)
 * runs PMADDWD mm,mm, mm,m64, the same register as both operands, a
 * PMADDWD of a PMADDWD result, and feeds the results straight into PSLLQ,
 * PACKSSDW, PUNPCKHDQ, PSRLQ, MOVD r32,mm and PADDD. Data sets: 8000h*8000h
 * in both pairs (each sum wraps to 80000000h), negative products, mixed
 * signs, extremes and pseudo-random words. The m64 operand of one PMADDWD
 * per copy comes through EBX: misaligned, across a page boundary, and twice
 * on a not-present page (once across the boundary into it); the #PF handler
 * logs error code, EIP, CR2 and the destination register, then skips the
 * instruction. check_pm32_pmaddwd() compares every stored value with
 * results computed here.
 * -------------------------------------------------------------------------- */
#define PMADDWD_SETS     8
#define PMADDWD_IN       0x00200000u /* A, B per set (16 bytes) */
#define PMADDWD_PTRS     0x00200800u /* EBX per set */
#define PMADDWD_MEM      0x00230000u /* m64 operands, 3 pages */
#define PMADDWD_NP       0x00400000u /* not-present page */
#define PMADDWD_OUT      0x00210000u /* output window */
#define PMADDWD_LOG      (PMADDWD_OUT + 0x10u) /* #PF log, 24 bytes per fault */
#define PMADDWD_MM7      (PMADDWD_OUT + 0xf0u)
#define PMADDWD_RES      (PMADDWD_OUT + 0x100u)
#define PMADDWD_STRIDE   0x60u
#define PMADDWD_OUT_LEN  (0x100u + PMADDWD_SETS * PMADDWD_STRIDE)
#define PMADDWD_FAULT_A  4 /* set whose m64 operand crosses into the not-present page */
#define PMADDWD_FAULT_B  7 /* set whose m64 operand is on the not-present page */

static uint64_t pmaddwd_a[PMADDWD_SETS];
static uint64_t pmaddwd_b[PMADDWD_SETS];
static uint32_t pmaddwd_ptr[PMADDWD_SETS];
static uint32_t pmaddwd_fault_eip[2]; /* PMADDWD MM6,[EBX] in copy 0 and 1 */

static uint64_t
pack_w(uint16_t w0, uint16_t w1, uint16_t w2, uint16_t w3)
{
    return (uint64_t) w0 | ((uint64_t) w1 << 16) | ((uint64_t) w2 << 32) | ((uint64_t) w3 << 48);
}

static uint64_t
ref_pmaddwd(uint64_t a, uint64_t b)
{
    uint64_t r = 0;

    for (int d = 0; d < 2; d++) {
        int32_t  p0  = (int32_t) (int16_t) (a >> (d * 32)) * (int16_t) (b >> (d * 32));
        int32_t  p1  = (int32_t) (int16_t) (a >> (d * 32 + 16)) * (int16_t) (b >> (d * 32 + 16));
        uint32_t sum = (uint32_t) p0 + (uint32_t) p1; /* wraps: 8000h*8000h*2 = 80000000h */
        r |= (uint64_t) sum << (d * 32);
    }
    return r;
}

static uint16_t
ref_sat16(uint32_t v)
{
    int32_t s = (int32_t) v;

    return (uint16_t) (s > 32767 ? 32767 : (s < -32768 ? -32768 : s));
}

static uint64_t
ref_packssdw(uint64_t d, uint64_t s)
{
    return pack_w(ref_sat16((uint32_t) d), ref_sat16((uint32_t) (d >> 32)),
                  ref_sat16((uint32_t) s), ref_sat16((uint32_t) (s >> 32)));
}

static uint64_t
ref_paddd(uint64_t a, uint64_t b)
{
    return (uint64_t) (uint32_t) ((uint32_t) a + (uint32_t) b)
        | ((uint64_t) (uint32_t) ((uint32_t) (a >> 32) + (uint32_t) (b >> 32)) << 32);
}

static int
pmaddwd_set_faults(int set)
{
    return set == PMADDWD_FAULT_A || set == PMADDWD_FAULT_B;
}

static void
emit_pmaddwd_body(x86_buf_t *b, int copy)
{
    xb_u8(b, 0x8b); xb_u8(b, 0x1a);                                     /* MOV EBX, [EDX] */
    xb_u8(b, 0x0f); xb_u8(b, 0x6f); xb_u8(b, 0x06);                     /* MOVQ MM0, [ESI] (A) */
    xb_u8(b, 0x0f); xb_u8(b, 0x6f); xb_u8(b, 0x4e); xb_u8(b, 0x08);     /* MOVQ MM1, [ESI+8] (B) */
    xb_u8(b, 0x0f); xb_u8(b, 0x6f); xb_u8(b, 0xd0);                     /* MOVQ MM2, MM0 */
    xb_u8(b, 0x0f); xb_u8(b, 0xf5); xb_u8(b, 0xd1);                     /* PMADDWD MM2, MM1 */
    xb_u8(b, 0x0f); xb_u8(b, 0x6f); xb_u8(b, 0xd8);                     /* MOVQ MM3, MM0 */
    xb_u8(b, 0x0f); xb_u8(b, 0xf5); xb_u8(b, 0x5e); xb_u8(b, 0x08);     /* PMADDWD MM3, [ESI+8] */
    xb_u8(b, 0x0f); xb_u8(b, 0x6f); xb_u8(b, 0xe1);                     /* MOVQ MM4, MM1 */
    xb_u8(b, 0x0f); xb_u8(b, 0xf5); xb_u8(b, 0xe4);                     /* PMADDWD MM4, MM4 */
    xb_u8(b, 0x0f); xb_u8(b, 0xfe); xb_u8(b, 0xfc);                     /* PADDD MM7, MM4 */
    xb_u8(b, 0x0f); xb_u8(b, 0x6f); xb_u8(b, 0xf0);                     /* MOVQ MM6, MM0 */
    pmaddwd_fault_eip[copy] = xb_pc(b);
    xb_u8(b, 0x0f); xb_u8(b, 0xf5); xb_u8(b, 0x33);                     /* PMADDWD MM6, [EBX] (may #PF) */
    xb_u8(b, 0x0f); xb_u8(b, 0x6f); xb_u8(b, 0xe8);                     /* MOVQ MM5, MM0 */
    xb_u8(b, 0x0f); xb_u8(b, 0xf5); xb_u8(b, 0xe9);                     /* PMADDWD MM5, MM1 */
    xb_u8(b, 0x0f); xb_u8(b, 0xf5); xb_u8(b, 0xed);                     /* PMADDWD MM5, MM5 */
    xb_u8(b, 0x0f); xb_u8(b, 0x7f); xb_u8(b, 0x17);                     /* MOVQ [EDI], MM2 */
    xb_u8(b, 0x0f); xb_u8(b, 0x7f); xb_u8(b, 0x5f); xb_u8(b, 0x08);     /* MOVQ [EDI+08h], MM3 */
    xb_u8(b, 0x0f); xb_u8(b, 0x7f); xb_u8(b, 0x67); xb_u8(b, 0x10);     /* MOVQ [EDI+10h], MM4 */
    xb_u8(b, 0x0f); xb_u8(b, 0x7f); xb_u8(b, 0x77); xb_u8(b, 0x18);     /* MOVQ [EDI+18h], MM6 */
    xb_u8(b, 0x0f); xb_u8(b, 0x7f); xb_u8(b, 0x6f); xb_u8(b, 0x38);     /* MOVQ [EDI+38h], MM5 */
    xb_u8(b, 0x0f); xb_u8(b, 0x7e); xb_u8(b, 0xd0);                     /* MOVD EAX, MM2 */
    xb_u8(b, 0x89); xb_u8(b, 0x47); xb_u8(b, 0x40);                     /* MOV [EDI+40h], EAX */
    xb_u8(b, 0x0f); xb_u8(b, 0x7e); xb_u8(b, 0xf0);                     /* MOVD EAX, MM6 */
    xb_u8(b, 0x89); xb_u8(b, 0x47); xb_u8(b, 0x44);                     /* MOV [EDI+44h], EAX */
    xb_u8(b, 0x0f); xb_u8(b, 0x73); xb_u8(b, 0xd5); xb_u8(b, 0x20);     /* PSRLQ MM5, 32 */
    xb_u8(b, 0x0f); xb_u8(b, 0x7e); xb_u8(b, 0xe8);                     /* MOVD EAX, MM5 */
    xb_u8(b, 0x89); xb_u8(b, 0x47); xb_u8(b, 0x48);                     /* MOV [EDI+48h], EAX */
    xb_u8(b, 0x0f); xb_u8(b, 0x6b); xb_u8(b, 0xdc);                     /* PACKSSDW MM3, MM4 */
    xb_u8(b, 0x0f); xb_u8(b, 0x7f); xb_u8(b, 0x5f); xb_u8(b, 0x28);     /* MOVQ [EDI+28h], MM3 */
    xb_u8(b, 0x0f); xb_u8(b, 0x6a); xb_u8(b, 0xf2);                     /* PUNPCKHDQ MM6, MM2 */
    xb_u8(b, 0x0f); xb_u8(b, 0x7f); xb_u8(b, 0x77); xb_u8(b, 0x30);     /* MOVQ [EDI+30h], MM6 */
    xb_u8(b, 0x0f); xb_u8(b, 0x73); xb_u8(b, 0xf2); xb_u8(b, 0x0d);     /* PSLLQ MM2, 13 */
    xb_u8(b, 0x0f); xb_u8(b, 0x7f); xb_u8(b, 0x57); xb_u8(b, 0x20);     /* MOVQ [EDI+20h], MM2 */
    xb_u8(b, 0x83); xb_u8(b, 0xc6); xb_u8(b, 0x10);                     /* ADD ESI, 16 */
    xb_u8(b, 0x83); xb_u8(b, 0xc7); xb_u8(b, (uint8_t) PMADDWD_STRIDE); /* ADD EDI, stride */
    xb_u8(b, 0x83); xb_u8(b, 0xc2); xb_u8(b, 0x04);                     /* ADD EDX, 4 */
}

static void
setup_pm32_pmaddwd(void)
{
    static const uint16_t pool[] = { 0x8000, 0x7fff, 0xffff, 0x0001, 0x0000, 0x8001, 0xfffe, 0x4000 };
    uint32_t              seed   = 0x2545f491u;

    harness_setup_pm32(0x00001000u, 0x00100000u, 0x00180000u, 1, PMADDWD_NP, 0x00002000u);
    harness_install_idt_gate32(0x00002000u, 14, 0x08, 0x00100800u, 0);

    pmaddwd_a[0] = pack_w(0x8000, 0x8000, 0x8000, 0x8000); /* both sums 80000000h */
    pmaddwd_b[0] = pack_w(0x8000, 0x8000, 0x8000, 0x8000);
    pmaddwd_a[1] = pack_w((uint16_t) -3, (uint16_t) -1000, 7, (uint16_t) -32767); /* negative products */
    pmaddwd_b[1] = pack_w(5, 2000, (uint16_t) -9, 32767);
    pmaddwd_a[2] = pack_w(0x7fff, 0x8000, 0xffff, 0x0001); /* mixed signs */
    pmaddwd_b[2] = pack_w(0x7fff, 0x7fff, 0xffff, 0x8000);
    pmaddwd_a[3] = pack_w(0x8000, 0x7fff, 0x8000, 0x8000);
    pmaddwd_b[3] = pack_w(0x8000, 0x8000, 0x7fff, 0x8001);
    for (int i = 4; i < PMADDWD_SETS; i++) {
        uint16_t w[8];
        for (int j = 0; j < 8; j++) {
            seed = seed * 1103515245u + 12345u;
            w[j] = (seed & 0x80000000u) ? pool[(seed >> 16) & 7] : (uint16_t) (seed >> 8);
        }
        pmaddwd_a[i] = pack_w(w[0], w[1], w[2], w[3]);
        pmaddwd_b[i] = pack_w(w[4], w[5], w[6], w[7]);
    }
    for (int i = 0; i < PMADDWD_SETS; i++) {
        harness_mem_w64(PMADDWD_IN + i * 16u, pmaddwd_a[i]);
        harness_mem_w64(PMADDWD_IN + i * 16u + 8u, pmaddwd_b[i]);
    }

    /* m64 operands: pseudo-random words, extremes in places */
    for (uint32_t off = 0; off < 0x3000u; off += 2) {
        seed = seed * 1103515245u + 12345u;
        harness_mem_w16(PMADDWD_MEM + off, (seed & 0x40000000u) ? pool[(seed >> 16) & 7] : (uint16_t) (seed >> 8));
    }
    harness_mem_w32(PMADDWD_NP - 4u, 0x80008000u); /* low half of the operand crossing into the not-present page */
    pmaddwd_ptr[0]               = PMADDWD_MEM + 0x0ffcu; /* across a page boundary */
    pmaddwd_ptr[1]               = PMADDWD_MEM + 0x1003u; /* misaligned */
    pmaddwd_ptr[2]               = PMADDWD_MEM + 0x1ff9u; /* misaligned, across a page boundary */
    pmaddwd_ptr[3]               = PMADDWD_MEM + 0x2000u;
    pmaddwd_ptr[PMADDWD_FAULT_A] = PMADDWD_NP - 4u;       /* #PF, across into the not-present page */
    pmaddwd_ptr[5]               = PMADDWD_MEM + 0x0ffeu;
    pmaddwd_ptr[6]               = PMADDWD_MEM + 0x1ffcu;
    pmaddwd_ptr[PMADDWD_FAULT_B] = PMADDWD_NP + 0x100u;   /* #PF */
    for (int i = 0; i < PMADDWD_SETS; i++)
        harness_mem_w32(PMADDWD_PTRS + i * 4u, pmaddwd_ptr[i]);

    memset(harness_ram_ptr(PMADDWD_OUT), 0xcc, PMADDWD_OUT_LEN);
    harness_mem_w32(PMADDWD_OUT, PMADDWD_LOG);

    x86_buf_t b;
    xb_init(&b, harness_ram_ptr(0x00100000u), 0x00100000u, 2048);
    xb_u8(&b, 0xbe); xb_u32(&b, PMADDWD_IN);                /* MOV ESI, inputs */
    xb_u8(&b, 0xbf); xb_u32(&b, PMADDWD_RES);               /* MOV EDI, results */
    xb_u8(&b, 0xba); xb_u32(&b, PMADDWD_PTRS);              /* MOV EDX, m64 pointers */
    xb_u8(&b, 0xb9); xb_u32(&b, PMADDWD_SETS / 2);          /* MOV ECX, iterations */
    xb_u8(&b, 0x0f); xb_u8(&b, 0xef); xb_u8(&b, 0xff);      /* PXOR MM7, MM7 */
    uint32_t top = xb_here(&b);
    emit_pmaddwd_body(&b, 0);
    emit_pmaddwd_body(&b, 1);
    xb_u8(&b, 0x49);                                        /* DEC ECX */
    xb_u8(&b, 0x0f); xb_u8(&b, 0x85);                       /* JNZ top */
    uint32_t j = xb_here(&b);
    xb_u32(&b, 0);
    xb_patch_rel32(&b, j, top);
    xb_u8(&b, 0x0f); xb_u8(&b, 0x7f); xb_u8(&b, 0x3d); xb_u32(&b, PMADDWD_MM7); /* MOVQ [MM7 out], MM7 */
    xb_u8(&b, 0x0f); xb_u8(&b, 0x77);                       /* EMMS */
    xb_exit(&b, 0);

    /* #PF handler at 0x100800: log err, EIP, CR2, MM6; skip the 3-byte PMADDWD MM6, [EBX] */
    x86_buf_t h;
    xb_init(&h, harness_ram_ptr(0x00100800u), 0x00100800u, 256);
    xb_u8(&h, 0x50);                                        /* PUSH EAX */
    xb_u8(&h, 0x52);                                        /* PUSH EDX */
    xb_u8(&h, 0x8b); xb_u8(&h, 0x15); xb_u32(&h, PMADDWD_OUT); /* MOV EDX, [log pointer] */
    xb_u8(&h, 0x8b); xb_u8(&h, 0x44); xb_u8(&h, 0x24); xb_u8(&h, 0x08); /* MOV EAX, [ESP+8] (err) */
    xb_u8(&h, 0x89); xb_u8(&h, 0x02);                       /* MOV [EDX], EAX */
    xb_u8(&h, 0x8b); xb_u8(&h, 0x44); xb_u8(&h, 0x24); xb_u8(&h, 0x0c); /* MOV EAX, [ESP+12] (EIP) */
    xb_u8(&h, 0x89); xb_u8(&h, 0x42); xb_u8(&h, 0x04);      /* MOV [EDX+4], EAX */
    xb_u8(&h, 0x0f); xb_u8(&h, 0x20); xb_u8(&h, 0xd0);      /* MOV EAX, CR2 */
    xb_u8(&h, 0x89); xb_u8(&h, 0x42); xb_u8(&h, 0x08);      /* MOV [EDX+8], EAX */
    xb_u8(&h, 0x0f); xb_u8(&h, 0x7f); xb_u8(&h, 0x72); xb_u8(&h, 0x10); /* MOVQ [EDX+16], MM6 */
    xb_u8(&h, 0x83); xb_u8(&h, 0xc2); xb_u8(&h, 0x18);      /* ADD EDX, 24 */
    xb_u8(&h, 0x89); xb_u8(&h, 0x15); xb_u32(&h, PMADDWD_OUT); /* MOV [log pointer], EDX */
    xb_u8(&h, 0x83); xb_u8(&h, 0x44); xb_u8(&h, 0x24); xb_u8(&h, 0x0c); xb_u8(&h, 0x03); /* ADD [ESP+12], 3 */
    xb_u8(&h, 0x5a);                                        /* POP EDX */
    xb_u8(&h, 0x58);                                        /* POP EAX */
    xb_u8(&h, 0x83); xb_u8(&h, 0xc4); xb_u8(&h, 0x04);      /* ADD ESP, 4 (error code) */
    xb_u8(&h, 0xcf);                                        /* IRETD */
}

static int
pmaddwd_expect64(const validate_case_t *tc, const char *side, const uint8_t *out, uint32_t off,
                 uint64_t expect, const char *what, int set)
{
    uint64_t v;

    memcpy(&v, out + off, 8);
    if (v == expect)
        return 0;
    fprintf(stderr, "  FAIL [%s]: %s set %d (%s) = 0x%016llx, expected 0x%016llx\n",
            tc->name, side, set, what, (unsigned long long) v, (unsigned long long) expect);
    return 1;
}

static int
pmaddwd_expect32(const validate_case_t *tc, const char *side, const uint8_t *out, uint32_t off,
                 uint32_t expect, const char *what, int set)
{
    uint32_t v;

    memcpy(&v, out + off, 4);
    if (v == expect)
        return 0;
    fprintf(stderr, "  FAIL [%s]: %s set %d (%s) = 0x%08x, expected 0x%08x\n",
            tc->name, side, set, what, v, expect);
    return 1;
}

static int
check_pm32_pmaddwd(const validate_case_t *tc, const char *side, const uint8_t *out)
{
    uint64_t mm7  = 0;
    int      errs = 0;
    int      flt  = 0;

    for (int i = 0; i < PMADDWD_SETS; i++) {
        const uint32_t o  = PMADDWD_RES - PMADDWD_OUT + (uint32_t) i * PMADDWD_STRIDE;
        const uint64_t a  = pmaddwd_a[i];
        const uint64_t b  = pmaddwd_b[i];
        const uint64_t r1 = ref_pmaddwd(a, b);
        const uint64_t r3 = ref_pmaddwd(b, b);
        const uint64_t r5 = ref_pmaddwd(r1, r1);
        uint64_t       r4;

        if (pmaddwd_set_faults(i)) {
            const uint32_t l = PMADDWD_LOG - PMADDWD_OUT + (uint32_t) flt * 24u;
            uint32_t       cr2;

            r4 = a; /* faulted: destination unchanged */
            errs += pmaddwd_expect32(tc, side, out, l, 0, "#PF error code", i);
            errs += pmaddwd_expect32(tc, side, out, l + 4, pmaddwd_fault_eip[i & 1], "#PF EIP", i);
            memcpy(&cr2, out + l + 8, 4);
            if (i == PMADDWD_FAULT_B)
                errs += pmaddwd_expect32(tc, side, out, l + 8, pmaddwd_ptr[i], "#PF CR2", i);
            else if ((cr2 & ~0xfffu) != PMADDWD_NP)
                errs += pmaddwd_expect32(tc, side, out, l + 8, PMADDWD_NP, "#PF CR2 page", i);
            errs += pmaddwd_expect64(tc, side, out, l + 16, a, "MM6 in #PF handler", i);
            flt++;
        } else {
            uint64_t m;
            memcpy(&m, harness_ram_ptr(pmaddwd_ptr[i]), 8);
            r4 = ref_pmaddwd(a, m);
        }
        mm7 = ref_paddd(mm7, r3);

        errs += pmaddwd_expect64(tc, side, out, o + 0x00, r1, "PMADDWD mm,mm", i);
        errs += pmaddwd_expect64(tc, side, out, o + 0x08, r1, "PMADDWD mm,[ESI+8]", i);
        errs += pmaddwd_expect64(tc, side, out, o + 0x10, r3, "PMADDWD mm4,mm4", i);
        errs += pmaddwd_expect64(tc, side, out, o + 0x18, r4, "PMADDWD mm,[EBX]", i);
        errs += pmaddwd_expect64(tc, side, out, o + 0x20, r1 << 13, "PSLLQ 13 of result", i);
        errs += pmaddwd_expect64(tc, side, out, o + 0x28, ref_packssdw(r1, r3), "PACKSSDW of results", i);
        errs += pmaddwd_expect64(tc, side, out, o + 0x30, (r4 >> 32) | (r1 & 0xffffffff00000000ull),
                                 "PUNPCKHDQ of results", i);
        errs += pmaddwd_expect64(tc, side, out, o + 0x38, r5, "PMADDWD of result, same reg", i);
        errs += pmaddwd_expect32(tc, side, out, o + 0x40, (uint32_t) r1, "MOVD r32 of result", i);
        errs += pmaddwd_expect32(tc, side, out, o + 0x44, (uint32_t) r4, "MOVD r32 of [EBX] result", i);
        errs += pmaddwd_expect32(tc, side, out, o + 0x48, (uint32_t) (r5 >> 32), "PSRLQ 32 + MOVD", i);
    }
    errs += pmaddwd_expect32(tc, side, out, 0, PMADDWD_LOG + 2u * 24u, "#PF log end (2 faults)", -1);
    errs += pmaddwd_expect64(tc, side, out, PMADDWD_MM7 - PMADDWD_OUT, mm7, "PADDD sum in MM7", -1);
    return errs;
}

/* --------------------------------------------------------------------------
 * 7. 32-bit PM: Self-Modifying Code (immediate patch + opcode flip)
 * -------------------------------------------------------------------------- */
static void
setup_pm32_smc(void)
{
    harness_setup_pm32(0x00001000u, 0x00100000u, 0x00180000u, 0, 0, 0);
    x86_buf_t b;
    xb_init(&b, harness_ram_ptr(0x00100000u), 0x00100000u, 4096);

    xb_u8(&b, 0x31); xb_u8(&b, 0xc0);         /* XOR EAX, EAX */
    xb_u8(&b, 0xb9); xb_u32(&b, 200u);        /* MOV ECX, 200 */
    xb_u8(&b, 0xbe); xb_u32(&b, 0x00100100u); /* ESI = target function */

    uint32_t top = xb_here(&b);
    /* Patch immediate at 0x100101 to ECX */
    xb_u8(&b, 0x89); xb_u8(&b, 0x4e); xb_u8(&b, 0x01); /* MOV [ESI+1], ECX */
    /* Flip opcode at 0x100105 between 0x05 (ADD EAX, imm32) and 0x2D (SUB EAX, imm32) via XOR byte [ESI+5], 0x28 */
    xb_u8(&b, 0x80); xb_u8(&b, 0x76); xb_u8(&b, 0x05); xb_u8(&b, 0x28);
    /* CALL ESI */
    xb_u8(&b, 0xff); xb_u8(&b, 0xd6);
    xb_u8(&b, 0x49); /* DEC ECX */
    xb_u8(&b, 0x75);
    uint32_t j = xb_here(&b);
    xb_u8(&b, 0x00);
    xb_patch_rel8(&b, j, top);

    xb_u8(&b, 0xa3); xb_u32(&b, 0x00200000u); /* MOV [0x200000], EAX */
    xb_exit(&b, 0);

    /* Target SMC function at 0x100100 */
    x86_buf_t f;
    xb_init(&f, harness_ram_ptr(0x00100100u), 0x00100100u, 64);
    xb_u8(&f, 0x05); xb_u32(&f, 0x00000001u); /* +0: ADD EAX, imm32 (imm at +1 patched) */
    xb_u8(&f, 0x05); xb_u32(&f, 0x00000013u); /* +5: opcode flipped 0x05 <-> 0x2D */
    xb_u8(&f, 0xc3);                          /* +10: RET */
}

/* --------------------------------------------------------------------------
 * 8. 32-bit PM with Paging: #PF fault delivery + exact EFLAGS preservation
 * -------------------------------------------------------------------------- */
static void
setup_pm32_paging_pf(void)
{
    /* Unmap page 0x00400000 */
    harness_setup_pm32(0x00001000u, 0x00100000u, 0x00180000u, 1, 0x00400000u, 0x00002000u);
    harness_install_idt_gate32(0x00002000u, 14, 0x08, 0x00100200u, 0);

    x86_buf_t b;
    xb_init(&b, harness_ram_ptr(0x00100000u), 0x00100000u, 512);
    /* Set distinctive lazy flags right before faulting load (critical for M5!) */
    xb_u8(&b, 0xb8); xb_u32(&b, 0x7fffffffu);
    xb_u8(&b, 0x05); xb_u32(&b, 0x00000001u); /* ADD -> OF=1, SF=1, AF=1, PF=1, ZF=0, CF=0 */
    xb_u8(&b, 0xbb); xb_u32(&b, 0x00400123u); /* Unmapped address */
    xb_u8(&b, 0x8b); xb_u8(&b, 0x0b);         /* MOV ECX, [EBX] -> #PF! */
    /* Should not reach here */
    xb_exit(&b, 99);

    /* #PF handler at 0x100200: stack has [ESP+0]=err, [ESP+4]=EIP, [ESP+8]=CS, [ESP+12]=EFLAGS */
    x86_buf_t h;
    xb_init(&h, harness_ram_ptr(0x00100200u), 0x00100200u, 256);
    xb_u8(&h, 0xbf); xb_u32(&h, 0x00200000u);
    xb_u8(&h, 0x8b); xb_u8(&h, 0x04); xb_u8(&h, 0x24);       /* MOV EAX, [ESP+0] (err) */
    xb_u8(&h, 0x89); xb_u8(&h, 0x07);                         /* [0x200000] = err */
    xb_u8(&h, 0x8b); xb_u8(&h, 0x44); xb_u8(&h, 0x24); xb_u8(&h, 0x04); /* EIP */
    xb_u8(&h, 0x89); xb_u8(&h, 0x47); xb_u8(&h, 0x04);
    xb_u8(&h, 0x8b); xb_u8(&h, 0x44); xb_u8(&h, 0x24); xb_u8(&h, 0x0c); /* EFLAGS */
    xb_u8(&h, 0x89); xb_u8(&h, 0x47); xb_u8(&h, 0x08);
    xb_u8(&h, 0x0f); xb_u8(&h, 0x20); xb_u8(&h, 0xd0);       /* MOV EAX, CR2 */
    xb_u8(&h, 0x89); xb_u8(&h, 0x47); xb_u8(&h, 0x0c);       /* [0x20000c] = CR2 */
    xb_exit(&h, 0);
}

/* --------------------------------------------------------------------------
 * 10b. 32-bit PM with paging: loads and stores of every size and kind, at
 *      the end of a page, misaligned, across pages, faulting (P3 not present,
 *      P4 read-only), on a device's handlers, into pages holding code, and
 *      after a CR3 load or INVLPG moved a page. The guest program and its
 *      memory map are in timing/v01_mem_access.s; checked against values
 *      computed here as well as interpreter against recompiler.
 * -------------------------------------------------------------------------- */
#define MA_OUT   0x00200000u
#define MA_D1    0x00380000u
#define MA_D2    0x00381000u
#define MA_P3    0x00382000u
#define MA_P4    0x00383000u
#define MA_E1    0x00386000u
#define MA_D2_AT 0x0038c000u /* D2 and E2 are not where their identity map puts them */
#define MA_E2_AT 0x0038e000u
#define MA_DEV   0xfe000000u /* at linear 0xf00000 */
#define MA_ITERS 6

static mem_mapping_t ma_dev_mapping;
static uint8_t       ma_dev_regs[0x1000];
static uint32_t      ma_dev_reads;
static uint32_t      ma_dev_writes;

static uint8_t
ma_dev_read_b(uint32_t addr, void *priv)
{
    (void) priv;
    return ma_dev_regs[addr & 0xfff];
}

static uint16_t
ma_dev_read_w(uint32_t addr, void *priv)
{
    uint16_t v;

    (void) priv;
    memcpy(&v, &ma_dev_regs[addr & 0xffe], 2);
    return v;
}

/* +0x100 counts its reads, +0x104 returns the number of writes */
static uint32_t
ma_dev_read_l(uint32_t addr, void *priv)
{
    uint32_t v;

    (void) priv;
    if ((addr & 0xfff) == 0x100)
        return ++ma_dev_reads;
    if ((addr & 0xfff) == 0x104)
        return ma_dev_writes;
    memcpy(&v, &ma_dev_regs[addr & 0xffc], 4);
    return v;
}

static void
ma_dev_write_b(uint32_t addr, uint8_t val, void *priv)
{
    (void) priv;
    ma_dev_writes++;
    ma_dev_regs[addr & 0xfff] = val;
}

static void
ma_dev_write_w(uint32_t addr, uint16_t val, void *priv)
{
    (void) priv;
    ma_dev_writes++;
    memcpy(&ma_dev_regs[addr & 0xffe], &val, 2);
}

static void
ma_dev_write_l(uint32_t addr, uint32_t val, void *priv)
{
    (void) priv;
    ma_dev_writes++;
    memcpy(&ma_dev_regs[addr & 0xffc], &val, 4);
}

static uint8_t
ma_dev_init(uint32_t off)
{
    return (uint8_t) (off * 13u + 5u);
}

/* D1 and D2 as the case starts; d holds both pages */
static void
ma_data_init(uint8_t *d)
{
    const double  d225 = 2.25, dm75 = -7.5, d3 = 3.0;
    const float   f15  = 1.5f;

    for (uint32_t i = 0; i < 0x1000u; i++) {
        d[i]           = (uint8_t) (i * 7u + 3u);
        d[0x1000u + i] = (uint8_t) (i * 11u + 1u);
    }
    memcpy(d + 0xff0, &d225, 8);
    memcpy(d + 0xff8, &f15, 4);
    memcpy(d + 0xffc, &dm75, 8); /* across D1/D2 */
    memcpy(d + 0x30c, &d3, 8);
}

static void
setup_pm32_mem_access(void)
{
    const uint64_t p3q = 0x0123456789abcdefull;
    const double   d5  = 5.0;
    uint8_t        d[0x2000];

    harness_setup_pm32(0x00001000u, 0x00100000u, 0x00180000u, 1, 0, 0x00002000u);
    harness_install_idt_gate32(0x00002000u, 14, 0x08, 0x00100c00u, 0);
    memcpy(harness_ram_ptr(0x00100000u), vcase_mem_access, sizeof(vcase_mem_access));
    ma_data_init(d);
    memcpy(harness_ram_ptr(MA_D1), d, 0x1000);
    memcpy(harness_ram_ptr(MA_D2_AT), d + 0x1000, 0x1000);
    memset(harness_ram_ptr(MA_D2), 0xee, 0x1000);
    harness_mem_w32(0x00021000u + (MA_D2 >> 12) * 4u, MA_D2_AT | 0x07u);
    harness_mem_w32(0x00021000u + ((MA_E1 >> 12) + 1) * 4u, MA_E2_AT | 0x07u);
    /* X: 0x1c0000 and 0x1c1000 at 0x1c8000, 0x700000-0x703000 at 0x780000 */
    for (uint32_t p = 0; p < 2; p++)
        harness_mem_w32(0x00021000u + (0x1c0u + p) * 4u, (0x001c8000u + (p << 12)) | 0x07u);
    for (uint32_t p = 0; p < 4; p++)
        harness_mem_w32(0x00021000u + (0x700u + p) * 4u, (0x00780000u + (p << 12)) | 0x07u);
    harness_mem_w32(MA_P3 + 0x10, 0x13579bdfu);
    harness_mem_w16(MA_P3 + 0x42, 0x2468);
    memcpy(harness_ram_ptr(MA_P3 + 0x60), &d5, 8);
    harness_mem_w64(MA_P3 + 0x88, p3q);
    harness_mem_w32(MA_P4 + 0x90, 0x01020304u);
    harness_mem_w32(0x00021000u + (0x00f00000u >> 12) * 4u, MA_DEV | 0x07u);
    harness_mem_w32(0x00201008u, !!(cpu_features & CPU_FEATURE_MMX));

    for (uint32_t i = 0; i < 0x1000u; i++)
        ma_dev_regs[i] = ma_dev_init(i);
    ma_dev_reads  = 0;
    ma_dev_writes = 0;
    /* mem_reset() (a new CPU) empties the mapping list */
    if (read_mapping[MA_DEV >> MEM_GRANULARITY_BITS] != &ma_dev_mapping) {
        memset(&ma_dev_mapping, 0, sizeof(ma_dev_mapping));
        mem_mapping_add(&ma_dev_mapping, MA_DEV, 0x1000,
                        ma_dev_read_b, ma_dev_read_w, ma_dev_read_l,
                        ma_dev_write_b, ma_dev_write_w, ma_dev_write_l,
                        NULL, MEM_MAPPING_EXTERNAL, NULL);
    }
}

static int
ma_expect(const validate_case_t *tc, const char *side, const uint8_t *out, uint32_t off,
          const void *expect, uint32_t len, const char *what)
{
    if (!memcmp(out + off, expect, len))
        return 0;
    fprintf(stderr, "  FAIL [%s]: %s %s at +0x%03x:", tc->name, side, what, off);
    for (uint32_t i = 0; i < len; i++)
        fprintf(stderr, " %02x", out[off + i]);
    fprintf(stderr, ", expected");
    for (uint32_t i = 0; i < len; i++)
        fprintf(stderr, " %02x", ((const uint8_t *) expect)[i]);
    fprintf(stderr, "\n");
    return 1;
}

static int
ma_expect32(const validate_case_t *tc, const char *side, const uint8_t *out, uint32_t off, uint32_t v, const char *what)
{
    return ma_expect(tc, side, out, off, &v, 4, what);
}

static int
check_pm32_mem_access(const validate_case_t *tc, const char *side, const uint8_t *out)
{
    static const struct {
        uint32_t err;
        uint32_t cr2; /* 0: the page of P3, any byte (an access across D2/P3) */
    } faults[] = {
        { 0, MA_P3 + 0x10 }, { 2, MA_P3 + 0x20 }, { 2, MA_P3 + 0x31 }, { 0, MA_P3 + 0x42 },
        { 2, MA_P3 + 0x54 }, { 0, MA_P3 + 0x60 }, { 2, MA_P3 + 0x70 }, { 2, 0 }, { 0, 0 },
        { 3, MA_P4 + 0x80 }, { 3, MA_P4 + 0x91 }, { 0, MA_P3 + 0x88 }, { 2, MA_P3 + 0x90 }
    };
    const int      mmx = !!(cpu_features & CPU_FEATURE_MMX);
    const int      per = mmx ? 13 : 11;
    const uint32_t it  = MA_ITERS - 1;
    const uint32_t ebx = it * 4u + 0x11223344u, edx = ~ebx;
    const double   d225 = 2.25, d15 = 1.5, d3 = 3.0, dm75 = -7.5, d5 = 5.0;
    const float    f225 = 2.25f;
    uint8_t        d[0x2000];
    uint8_t        e[0x10];
    uint64_t       mm0, mm1, mm2;
    uint32_t       v;
    int            errs = 0;

    /* loads from D1 (never written) */
    ma_data_init(d);
    errs += ma_expect(tc, side, out, 0x000, d + 0xffc, 4, "MOV r32, last dword");
    errs += ma_expect(tc, side, out, 0x004, d + 0xffe, 2, "MOV r16, last word");
    errs += ma_expect(tc, side, out, 0x006, d + 0xfff, 1, "MOV r8, last byte");
    errs += ma_expect(tc, side, out, 0x007, d + 0xffd, 1, "MOV DH");
    errs += ma_expect(tc, side, out, 0x008, &d15, 8, "FLD m32");
    errs += ma_expect(tc, side, out, 0x010, &d225, 8, "FLD m64");
    errs += ma_expect(tc, side, out, 0x018, d + 0x101, 4, "MOV r32, misaligned");
    errs += ma_expect(tc, side, out, 0x01c, d + 0x203, 2, "MOV r16, misaligned");
    errs += ma_expect(tc, side, out, 0x020, &d3, 8, "FLD m64, misaligned");
    errs += ma_expect(tc, side, out, 0x028, d + 0xffe, 4, "MOV r32, across D1/D2");
    errs += ma_expect(tc, side, out, 0x02c, d + 0xfff, 2, "MOV r16, across D1/D2");
    errs += ma_expect(tc, side, out, 0x030, &dm75, 8, "FLD m64, across D1/D2");
    errs += ma_expect(tc, side, out, 0x038, d + 0xff8, 4, "MOV EAX, moffs");
    errs += ma_expect32(tc, side, out, 0x03c, d[0x7ff] + it, "MOVZX");
    memcpy(&mm0, d + 0xff8, 8);
    memcpy(&mm1, d + 0xffc, 8);
    memcpy(&mm2, d + 0x105, 8);
    mm0 = ((mm0 + mm1) & 0xffffffffull) | ((((mm0 >> 32) + (mm1 >> 32)) & 0xffffffffull) << 32);

    /* the stores to D2 0xfc0-0xfff and across E1/E2, in program order */
    memcpy(&d[0x1ff8], &d225, 8);
    memcpy(&d[0x1ff4], &f225, 4);
    memcpy(&d[0x1ffc], &ebx, 4);
    memcpy(&d[0x1ffe], &edx, 2);
    d[0x1fff] = (uint8_t) (ebx >> 8);
    d[0x1fef] = 0x77;
    d[0x1fec] = 0x34;
    d[0x1fed] = 0x12;
    v = 0xcafebabeu;
    memcpy(&d[0x1fe8], &v, 4);
    memset(&d[0x1fe4], 0, 4);
    memcpy(&d[0x1fe0], &edx, 4);
    memcpy(&d[0x1fdd], &ebx, 4);
    memcpy(&d[0x1fdb], &edx, 2);
    d[0x1fc1] = (uint8_t) edx;
    memcpy(&d[0x1fd1], &f225, 4);
    v = 0xa5a5a5a5u; /* before the store across D2/P3 */
    memcpy(&d[0x1ffc], &v, 4);
    memcpy(&d[0x1ffe], &edx, 2);
    memset(e, 0, sizeof(e));
    memcpy(&e[3], &d3, 8);
    memcpy(&e[5], &ebx, 4);
    memcpy(&e[7], &edx, 2);
    if (mmx) {
        memcpy(&d[0x1fc8], &mm0, 8);
        memcpy(&d[0x1fc3], &mm2, 8);
        memcpy(&e[11], &mm0, 5);
    }
    errs += ma_expect(tc, side, out, 0x040, d + 0x1fc0, 0x40, "D2 0xfc0-0xfff");
    errs += ma_expect(tc, side, out, 0x080, e, 0x10, "E1 0xff8-E2 0x007");

    /* P3 and P4 (made present and writable again by the handler) */
    errs += ma_expect32(tc, side, out, 0x090, 0x13579bdfu, "MOV r32 from P3");
    errs += ma_expect(tc, side, out, 0x094, "\x68\x24", 2, "MOV r16 from P3");
    errs += ma_expect(tc, side, out, 0x098, &d5, 8, "FLD m64 from P3");
    errs += ma_expect32(tc, side, out, 0x0a0, 0xa5u | ((edx & 0xffffffu) << 8), "MOV r32 across D2/P3");
    errs += ma_expect32(tc, side, out, 0x0a4, 0x01025c04u, "P4 after MOV m8, imm");
    errs += ma_expect32(tc, side, out, 0x0a8, 0, "X");

    /* the device */
    v = (uint32_t) ma_dev_init(0x10) | (uint32_t) ma_dev_init(0x11) << 8 | (uint32_t) ma_dev_init(0x12) << 16 | (uint32_t) ma_dev_init(0x13) << 24;
    errs += ma_expect32(tc, side, out, 0x100, v, "device dword");
    errs += ma_expect(tc, side, out, 0x104, (uint8_t[]) { ma_dev_init(0x12), ma_dev_init(0x13) }, 2, "device word");
    errs += ma_expect(tc, side, out, 0x106, (uint8_t[]) { ma_dev_init(0x13) }, 1, "device byte");
    errs += ma_expect32(tc, side, out, 0x108, 0x40302010u + it, "device dword written");
    errs += ma_expect32(tc, side, out, 0x10c, ((0x40302010u + it) & 0xffffu) | (uint32_t) ma_dev_init(0x26) << 16 | 0x20000000u, "device word and AH written");
    errs += ma_expect32(tc, side, out, 0x110, 0x0badf00du, "device dword imm written");
    errs += ma_expect32(tc, side, out, 0x114, 2 * it + 1, "device reads (last first read)");
    errs += ma_expect32(tc, side, out, 0x118, MA_ITERS * (MA_ITERS + 1), "device reads (sum of second reads)");
    errs += ma_expect32(tc, side, out, 0x11c, 4 * MA_ITERS, "device writes");

    /* the patched code */
    errs += ma_expect32(tc, side, out, 0x140, it * 8u + 0x01020304u, "code after MOV m32");
    errs += ma_expect32(tc, side, out, 0x144, 1000u + ((it & 1) ? 0x00070000u + it : (uint32_t) -(0x00070000 + (int) it)), "code after XOR m8 and MOV m16");
    errs += ma_expect32(tc, side, out, 0x148, ((it * 8u + 0x01020304u) & ~0xffu) | (((it * 8u + 0x01020304u) >> 8) & 0xffu), "code after MOV m8");
    errs += ma_expect32(tc, side, out, 0x14c, it * 8u + 0x01020304u, "data in the loop's code page");

    /* L5 to A (even) or B (odd) with a CR3 load, L6 to B (even) or A with INVLPG */
    errs += ma_expect32(tc, side, out, 0x180, 0x5000u + it, "L5 read back");
    errs += ma_expect32(tc, side, out, 0x184, 0x6000u + it, "L6 read back");
    errs += ma_expect32(tc, side, out, 0x188, 0x5000u + ((it & 1) ? it - 1 : it), "A+0x40 (L5, even)");
    errs += ma_expect32(tc, side, out, 0x18c, 0x5000u + ((it & 1) ? it : it - 1), "B+0x40 (L5, odd)");
    errs += ma_expect32(tc, side, out, 0x190, 0x6000u + ((it & 1) ? it : it - 1), "A+0x80 (L6, odd)");
    errs += ma_expect32(tc, side, out, 0x194, 0x6000u + ((it & 1) ? it - 1 : it), "B+0x80 (L6, even)");

    if (mmx) {
        errs += ma_expect(tc, side, out, 0x1c0, d + 0xff8, 8, "MOVQ, last qword");
        errs += ma_expect(tc, side, out, 0x1c8, d + 0xffc, 8, "MOVQ, across D1/D2");
        errs += ma_expect(tc, side, out, 0x1d0, d + 0x105, 8, "MOVQ, misaligned");
        errs += ma_expect(tc, side, out, 0x1d8, "\xef\xcd\xab\x89\x67\x45\x23\x01", 8, "MOVQ from P3");
    }

    /* the #PF log: every access to P3 and P4 faults once in iterations 4-5 */
    errs += ma_expect32(tc, side, out, 0x1fc, MA_OUT + 0x200u + 16u * 2u * (uint32_t) per, "#PF log end");
    for (int n = 0; n < 2 * per; n++) {
        const uint32_t o = 0x200u + 16u * (uint32_t) n;
        const int      f = n % per;
        uint32_t       cr2;

        errs += ma_expect32(tc, side, out, o, faults[f].err, "#PF error code");
        memcpy(&cr2, out + o + 8, 4);
        if (faults[f].cr2)
            errs += ma_expect32(tc, side, out, o + 8, faults[f].cr2, "#PF CR2");
        else if ((cr2 & ~0xfffu) != MA_P3)
            errs += ma_expect32(tc, side, out, o + 8, MA_P3, "#PF CR2 page (across D2/P3)");
        if (f == 7)
            errs += ma_expect32(tc, side, out, o + 12, 0xa5a5a5a5u, "D2 at the #PF of a store across D2/P3");
    }
    return errs;
}

/* --------------------------------------------------------------------------
 * 9. 32-bit PM: #UD and #GP segment-limit fault delivery + EFLAGS preservation
 * -------------------------------------------------------------------------- */
static void
setup_pm32_gp_ud_fault(void)
{
    harness_setup_pm32(0x00001000u, 0x00100000u, 0x00180000u, 0, 0, 0x00002000u);
    harness_install_idt_gate32(0x00002000u, 6, 0x08, 0x00100200u, 0);  /* #UD */
    harness_install_idt_gate32(0x00002000u, 13, 0x08, 0x00100300u, 0); /* #GP */

    x86_buf_t b;
    xb_init(&b, harness_ram_ptr(0x00100000u), 0x00100000u, 512);
    /* First trigger #UD with known flags; #UD handler skips 2 bytes and IRETDs */
    xb_u8(&b, 0xb8); xb_u32(&b, 0x00000005u);
    xb_u8(&b, 0x2d); xb_u32(&b, 0x00000007u); /* SUB -> CF=1, SF=1, AF=1, PF=0, ZF=0, OF=0 */
    xb_u8(&b, 0x0f); xb_u8(&b, 0x0b);         /* UD2 -> #UD */
    /* Next load limited FS = 0x30 (limit 0xFF) and read past limit -> #GP! */
    xb_u8(&b, 0x66); xb_u8(&b, 0xb8); xb_u16(&b, 0x0030);
    xb_u8(&b, 0x8e); xb_u8(&b, 0xe0);         /* MOV FS, AX */
    xb_u8(&b, 0xb8); xb_u32(&b, 0x00000000u);
    xb_u8(&b, 0x85); xb_u8(&b, 0xc0);         /* TEST EAX, EAX -> ZF=1, PF=1 */
    xb_u8(&b, 0x64); xb_u8(&b, 0xa1); xb_u32(&b, 0x00000200u); /* MOV EAX, FS:[0x200] -> #GP! */
    xb_exit(&b, 99);

    /* #UD handler at 0x100200: save [ESP+0]=EIP, [ESP+8]=EFLAGS, advance EIP by 2, IRETD */
    x86_buf_t ud;
    xb_init(&ud, harness_ram_ptr(0x00100200u), 0x00100200u, 256);
    xb_u8(&ud, 0x8b); xb_u8(&ud, 0x04); xb_u8(&ud, 0x24);
    xb_u8(&ud, 0xa3); xb_u32(&ud, 0x00200000u); /* ud_eip */
    xb_u8(&ud, 0x8b); xb_u8(&ud, 0x44); xb_u8(&ud, 0x24); xb_u8(&ud, 0x08);
    xb_u8(&ud, 0xa3); xb_u32(&ud, 0x00200004u); /* ud_eflags */
    xb_u8(&ud, 0x83); xb_u8(&ud, 0x04); xb_u8(&ud, 0x24); xb_u8(&ud, 0x02); /* ADD [ESP], 2 */
    xb_u8(&ud, 0xcf); /* IRETD */

    /* #GP handler at 0x100300: save err, EIP, EFLAGS and exit */
    x86_buf_t gp;
    xb_init(&gp, harness_ram_ptr(0x00100300u), 0x00100300u, 256);
    xb_u8(&gp, 0x8b); xb_u8(&gp, 0x04); xb_u8(&gp, 0x24);
    xb_u8(&gp, 0xa3); xb_u32(&gp, 0x00200008u); /* gp_err */
    xb_u8(&gp, 0x8b); xb_u8(&gp, 0x44); xb_u8(&gp, 0x24); xb_u8(&gp, 0x04);
    xb_u8(&gp, 0xa3); xb_u32(&gp, 0x0020000cu); /* gp_eip */
    xb_u8(&gp, 0x8b); xb_u8(&gp, 0x44); xb_u8(&gp, 0x24); xb_u8(&gp, 0x0c);
    xb_u8(&gp, 0xa3); xb_u32(&gp, 0x00200010u); /* gp_eflags */
    xb_exit(&gp, 0);
}

/* --------------------------------------------------------------------------
 * 10. Virtual 8086 Mode: 16-bit loop in V86 + #GP trap on HLT to Ring-0 monitor
 * -------------------------------------------------------------------------- */
static void
setup_v86_mode(void)
{
    harness_setup_v86(0x00001000u, 0x00002000u, 0x00003000u,
                      0x00180000u, 0x00100200u,
                      0x0400, 0x0000, 0x0500, 0x0600, 0x1000);

    x86_buf_t b;
    xb_init(&b, harness_ram_ptr(0x00004000u), 0x0000, 512);
    xb_u8(&b, 0xb8); xb_u16(&b, 0x0001); /* MOV AX, 1 */
    xb_u8(&b, 0xbb); xb_u16(&b, 0x0001); /* MOV BX, 1 */
    xb_u8(&b, 0xb9); xb_u16(&b, 20);     /* MOV CX, 20 */
    uint32_t top = xb_here(&b);
    xb_u8(&b, 0x01); xb_u8(&b, 0xd8);    /* ADD AX, BX */
    xb_u8(&b, 0x93);                     /* XCHG AX, BX */
    xb_u8(&b, 0x49);                     /* DEC CX */
    xb_u8(&b, 0x75);
    uint32_t j = xb_here(&b);
    xb_u8(&b, 0x00);
    xb_patch_rel8(&b, j, top);
    xb_u8(&b, 0xa3); xb_u16(&b, 0x0000); /* MOV [DS:0], AX (phys 0x5000) */
    xb_u8(&b, 0xf4);                     /* HLT -> #GP into Ring-0 monitor! */

    /* Ring-0 #GP monitor at 0x100200 */
    x86_buf_t gp;
    xb_init(&gp, harness_ram_ptr(0x00100200u), 0x00100200u, 256);
    /* Load flat DS=0x10, store V86 result & VM bit of pushed EFLAGS to 0x200000 */
    xb_u8(&gp, 0x66); xb_u8(&gp, 0xba); xb_u16(&gp, 0x0010);
    xb_u8(&gp, 0x8e); xb_u8(&gp, 0xda); /* MOV DS, DX */
    xb_u8(&gp, 0x89); xb_u8(&gp, 0x05); xb_u32(&gp, 0x00200000u); /* EAX */
    xb_u8(&gp, 0x89); xb_u8(&gp, 0x1d); xb_u32(&gp, 0x00200004u); /* EBX */
    xb_u8(&gp, 0x8b); xb_u8(&gp, 0x44); xb_u8(&gp, 0x24); xb_u8(&gp, 0x0c); /* pushed EFLAGS (has VM=1!) */
    xb_u8(&gp, 0xa3); xb_u32(&gp, 0x00200008u);
    xb_u8(&gp, 0x0f); xb_u8(&gp, 0xb7); xb_u8(&gp, 0x05); xb_u32(&gp, 0x00005000u); /* [0x5000] */
    xb_u8(&gp, 0xa3); xb_u32(&gp, 0x0020000cu);
    xb_exit(&gp, 0);
}

/* --------------------------------------------------------------------------
 * pm32_mmx_stale_walk: MOVQ [m],MM0 with its displacement on the next page
 * takes #MF (a pending 0/0) before its displacement is walked for. The handler
 * takes that page away and runs MOVD [m],MM0, which a Cyrix does not compile:
 * it must not walk to the page the MOVQ left behind (no #PF).
 * -------------------------------------------------------------------------- */
#define SW_OUT 0x00200000u /* #PF count, CR2; +10h MOVD, +20h MOVQ, +100h MM0 */
#define SW_PTE (0x00021000u + 0x111u * 4u)

static void
sw_map(x86_buf_t *b, uint32_t pte)
{
    /* No ModR/M with memory: none of these has a fetch_ea of its own */
    xb_u8(b, 0xb8); xb_u32(b, pte);                    /* MOV EAX, pte */
    xb_u8(b, 0xa3); xb_u32(b, SW_PTE);                 /* MOV [SW_PTE], EAX */
    xb_u8(b, 0x0f); xb_u8(b, 0x20); xb_u8(b, 0xd8);    /* MOV EAX, CR3 */
    xb_u8(b, 0x0f); xb_u8(b, 0x22); xb_u8(b, 0xd8);    /* MOV CR3, EAX */
    xb_u8(b, 0xeb); xb_u8(b, 0x00);                    /* JMP $+2 */
}

static void
setup_pm32_mmx_stale_walk(void)
{
    x86_buf_t b;

    harness_setup_pm32(0x00001000u, 0x00100000u, 0x00180000u, 1, 0, 0x00002000u);
    harness_set_cr0_bits(0x20); /* NE */
    harness_install_idt_gate32(0x00002000u, 16, 0x08, 0x00100400u, 0);
    harness_install_idt_gate32(0x00002000u, 14, 0x08, 0x00100600u, 0);
    memset(harness_ram_ptr(SW_OUT), 0, 0x40);
    harness_mem_w16(SW_OUT + 0x108u, 0x037e); /* invalid operation unmasked */
    harness_mem_w64(SW_OUT + 0x100u, 0x0123456789abcdefull);

    xb_init(&b, harness_ram_ptr(0x00100000u), 0x00100000u, 512);
    xb_u8(&b, 0x0f); xb_u8(&b, 0x6f); xb_u8(&b, 0x05); xb_u32(&b, SW_OUT + 0x100u); /* MOVQ MM0, [m] */
    xb_u8(&b, 0xbe); xb_u32(&b, 10);                   /* MOV ESI, 10 */
    xb_u8(&b, 0xeb); xb_u8(&b, 0x00);                  /* JMP $+2 */
    uint32_t top = xb_here(&b);
    xb_u8(&b, 0xdb); xb_u8(&b, 0xe3);                  /* FNINIT */
    xb_u8(&b, 0xd9); xb_u8(&b, 0x2d); xb_u32(&b, SW_OUT + 0x108u); /* FLDCW [m] */
    xb_u8(&b, 0xd9); xb_u8(&b, 0xee);                  /* FLDZ */
    xb_u8(&b, 0xd9); xb_u8(&b, 0xee);                  /* FLDZ */
    xb_u8(&b, 0x83); xb_u8(&b, 0xfe); xb_u8(&b, 5);    /* CMP ESI, 5 */
    xb_u8(&b, 0x77); xb_u8(&b, 2);                     /* JA +2: the first rounds only compile the MOVQ */
    xb_u8(&b, 0xde); xb_u8(&b, 0xf9);                  /* FDIVP: pending, TOP as without it */
    xb_u8(&b, 0xbb);                                   /* MOV EBX, back */
    uint32_t back = xb_here(&b);
    xb_u32(&b, 0);
    xb_u8(&b, 0xe9); xb_u32(&b, 0x00110ff0u - (0x00100000u + xb_here(&b) + 4u)); /* JMP 110ff0h */
    harness_mem_w32(0x00100000u + back, 0x00100000u + xb_here(&b));
    xb_u8(&b, 0x4e);                                   /* DEC ESI */
    xb_u8(&b, 0x0f); xb_u8(&b, 0x85);                  /* JNZ top */
    uint32_t j = xb_here(&b);
    xb_u32(&b, 0);
    xb_patch_rel32(&b, j, top);
    xb_exit(&b, 0);

    xb_init(&b, harness_ram_ptr(0x00110ff0u), 0x00110ff0u, 64);
    for (int i = 0; i < 11; i++)
        xb_u8(&b, 0x90);                               /* NOP: the opcode's fetch ends with the page, the displacement does not */
    xb_u8(&b, 0x0f); xb_u8(&b, 0x7f); xb_u8(&b, 0x05); xb_u32(&b, SW_OUT + 0x20u); /* MOVQ [m], MM0 */
    xb_u8(&b, 0xff); xb_u8(&b, 0xe3);                  /* JMP EBX */

    /* #MF */
    xb_init(&b, harness_ram_ptr(0x00100400u), 0x00100400u, 256);
    xb_u8(&b, 0xdb); xb_u8(&b, 0xe2);                  /* FNCLEX */
    sw_map(&b, 0);
    xb_u8(&b, 0x0f); xb_u8(&b, 0x7e); xb_u8(&b, 0x05); xb_u32(&b, SW_OUT + 0x10u); /* MOVD [m], MM0 */
    sw_map(&b, 0x00111007u);
    xb_u8(&b, 0x83); xb_u8(&b, 0x04); xb_u8(&b, 0x24); xb_u8(&b, 0x07); /* ADD [ESP], 7: past the MOVQ */
    xb_u8(&b, 0xcf);                                   /* IRETD */

    /* #PF: count it, map the page, try again */
    xb_init(&b, harness_ram_ptr(0x00100600u), 0x00100600u, 256);
    xb_u8(&b, 0xff); xb_u8(&b, 0x05); xb_u32(&b, SW_OUT); /* INC [count] */
    xb_u8(&b, 0x0f); xb_u8(&b, 0x20); xb_u8(&b, 0xd0); /* MOV EAX, CR2 */
    xb_u8(&b, 0xa3); xb_u32(&b, SW_OUT + 4u);          /* MOV [CR2 out], EAX */
    sw_map(&b, 0x00111007u);
    xb_u8(&b, 0x83); xb_u8(&b, 0xc4); xb_u8(&b, 0x04); /* ADD ESP, 4 */
    xb_u8(&b, 0xcf);                                   /* IRETD */
}

static const validate_case_t g_validate_cases[] = {
    { "real_alu_flags",        "pentium_p55c", setup_real_alu_flags,        0x00002000u, 8,   0, 0, 5000000 },
    { "pm16_seg_branch",       "pentium_p55c", setup_pm16_seg_branch,       0x00020000u, 128, 0, 0, 5000000 },
    { "pm32_highbyte_alu",     "pentium_p55c", setup_pm32_highbyte_alu,     0x00200000u, 32,  0, 0, 5000000 },
    { "pm32_flags_exhaustive", "pentium_p55c", setup_pm32_flags_exhaustive, 0x00200000u, 12,  0, 0, 5000000 },
    { "pm32_x87_fpu",          "pentium_p55c", setup_pm32_x87_fpu,          0x00200080u, 64,  1, 0, 5000000 },
    { "pm32_mmx_3dnow",        "k6_2",        setup_pm32_mmx_3dnow,        0x00200040u, 32,  0, 1, 5000000 },
    { "pm32_mmx_pmaddwd",      "k6_2",        setup_pm32_pmaddwd,          PMADDWD_OUT, PMADDWD_OUT_LEN, 0, 1, 5000000, 0, check_pm32_pmaddwd },
    { "pm32_mmx_stale_walk",   "cx6x86mx",    setup_pm32_mmx_stale_walk,   SW_OUT,      0x40, 0, 1, 5000000 },
    { "pm32_smc",              "pentium_p55c", setup_pm32_smc,              0x00200000u, 4,   0, 0, 5000000 },
    { "pm32_paging_pf",        "pentium_p55c", setup_pm32_paging_pf,        0x00200000u, 16,  0, 0, 5000000 },
    { "pm32_mem_access",       "pentium_p55c", setup_pm32_mem_access,       MA_OUT,      1024, 0, 0, 5000000, 0, check_pm32_mem_access },
    { "pm32_gp_ud_fault",      "pentium_p55c", setup_pm32_gp_ud_fault,      0x00200000u, 20,  0, 0, 5000000 },
    { "v86_mode",              "pentium_p55c", setup_v86_mode,              0x00200000u, 16,  0, 0, 5000000 },
};

/* --verbose: the sequences (describe's text after the iteration) that
   differ anywhere, with how many words */
static void
summarize_diffs(const validate_case_t *tc, const uint8_t *interp_mem, const uint8_t *dyn_mem)
{
    enum { MAX_KINDS = 4096, MAX_SHOWN = 48 };
    static char kinds[MAX_KINDS][160];
    int         counts[MAX_KINDS];
    uint32_t    first[MAX_KINDS];
    int         nk = 0;

    for (uint32_t i = 0; i + 4 <= tc->out_len; i += 4) {
        char        what[200];
        const char *k;
        char       *plus;

        if (!memcmp(interp_mem + i, dyn_mem + i, 4))
            continue;
        tc->describe(i, what, sizeof(what));
        if (strncmp(what, "iter ", 5) && strncmp(what, "tail ", 5))
            continue; /* the logs: they follow the outputs */
        k = strstr(what, ": ");
        k = k ? k + 2 : what;
        plus = strrchr(what, '+');
        if (plus && plus > k)
            plus[-1] = 0;
        int j;
        for (j = 0; j < nk && strcmp(kinds[j], k); j++)
            ;
        if (j == nk) {
            if (nk == MAX_KINDS)
                continue;
            snprintf(kinds[nk], sizeof(kinds[0]), "%s", k);
            first[nk]    = i;
            counts[nk++] = 0;
        }
        counts[j]++;
    }
    fprintf(stderr, "    %d sequences differ in some iteration%s\n", nk, (nk > MAX_SHOWN) ? ", the first:" : ":");
    for (int j = 0; j < nk && j < MAX_SHOWN; j++)
        fprintf(stderr, "    differs: %-48s %4d words, first +0x%x: interp=%08x dyn=%08x\n", kinds[j], counts[j],
                first[j], *(const uint32_t *) (interp_mem + first[j]), *(const uint32_t *) (dyn_mem + first[j]));
}

static int
compare_snapshots(const validate_case_t *tc,
                  const guest_state_snapshot_t *interp, const uint8_t *interp_mem,
                  const guest_state_snapshot_t *dyn, const uint8_t *dyn_mem)
{
    int errs = 0;

    if (interp->exit_code != 0 || dyn->exit_code != 0) {
        fprintf(stderr, "  FAIL [%s]: exit_code interp=%u dyn=%u (expected 0)\n",
                tc->name, interp->exit_code, dyn->exit_code);
        errs++;
    }
    if (!interp->done || !dyn->done) {
        fprintf(stderr, "  FAIL [%s]: did not reach its exit interp=%d dyn=%d (cycle limit or HLT), EIP interp=%08x dyn=%08x\n",
                tc->name, interp->done, dyn->done, interp->eip, dyn->eip);
        errs++;
    }
    if (interp->eip != dyn->eip) {
        fprintf(stderr, "  FAIL [%s]: EIP mismatch interp=0x%08x dyn=0x%08x\n",
                tc->name, interp->eip, dyn->eip);
        errs++;
    }
    if ((interp->eflags & 0x000208d5u) != (dyn->eflags & 0x000208d5u)) {
        fprintf(stderr, "  FAIL [%s]: EFLAGS mismatch interp=0x%08x dyn=0x%08x\n",
                tc->name, interp->eflags, dyn->eflags);
        errs++;
    }
    for (int i = 0; i < 8; i++) {
        if (interp->regs[i] != dyn->regs[i]) {
            fprintf(stderr, "  FAIL [%s]: reg[%d] mismatch interp=0x%08x dyn=0x%08x\n",
                    tc->name, i, interp->regs[i], dyn->regs[i]);
            errs++;
        }
    }
    if (tc->check_fpu && harness_softfloat) {
        /* The softfloat FPU: every 80-bit register, the tag word as kept,
           TOP, the whole status and control words */
        if (interp->sf_cwd != dyn->sf_cwd || interp->sf_swd != dyn->sf_swd ||
            interp->sf_tag != dyn->sf_tag || interp->sf_tos != dyn->sf_tos) {
            fprintf(stderr, "  FAIL [%s]: softfloat CW/SW/TAG/TOS mismatch interp=(%04x,%04x,%04x,%u) dyn=(%04x,%04x,%04x,%u)\n",
                    tc->name, interp->sf_cwd, interp->sf_swd, interp->sf_tag, interp->sf_tos,
                    dyn->sf_cwd, dyn->sf_swd, dyn->sf_tag, dyn->sf_tos);
            errs++;
        }
        if (cpu_dyn_accurate_fpu_env &&
            (interp->sf_fip != dyn->sf_fip || interp->sf_fdp != dyn->sf_fdp || interp->sf_fcs != dyn->sf_fcs ||
             interp->sf_fds != dyn->sf_fds || interp->sf_foo != dyn->sf_foo)) {
            fprintf(stderr, "  FAIL [%s]: softfloat pointers mismatch interp=(%04x:%08x %04x:%08x op %03x) dyn=(%04x:%08x %04x:%08x op %03x)\n",
                    tc->name, interp->sf_fcs, interp->sf_fip, interp->sf_fds, interp->sf_fdp, interp->sf_foo,
                    dyn->sf_fcs, dyn->sf_fip, dyn->sf_fds, dyn->sf_fdp, dyn->sf_foo);
            errs++;
        }
    }
    if ((tc->check_fpu || tc->check_mmx) && harness_softfloat) {
        for (int i = 0; i < 8; i++) {
            if (interp->sf_signexp[i] != dyn->sf_signexp[i] || interp->sf_signif[i] != dyn->sf_signif[i]) {
                fprintf(stderr, "  FAIL [%s]: softfloat R%d mismatch interp=%04x:%016llx dyn=%04x:%016llx\n",
                        tc->name, i, interp->sf_signexp[i], (unsigned long long) interp->sf_signif[i],
                        dyn->sf_signexp[i], (unsigned long long) dyn->sf_signif[i]);
                errs++;
            }
        }
    }
    if (tc->check_fpu && !harness_softfloat) {
        if (interp->top != dyn->top || interp->npxc != dyn->npxc) {
            fprintf(stderr, "  FAIL [%s]: FPU TOP/NPXC mismatch interp=(%d,0x%04x) dyn=(%d,0x%04x)\n",
                    tc->name, interp->top, interp->npxc, dyn->top, dyn->npxc);
            errs++;
        }
        for (int i = 0; i < 8; i++) {
            uint64_t a, b;
            memcpy(&a, &interp->st[i], 8);
            memcpy(&b, &dyn->st[i], 8);
            if (interp->tag[i] != dyn->tag[i] || a != b) {
                fprintf(stderr, "  FAIL [%s]: ST[%d] mismatch interp=(tag=%u,0x%016llx) dyn=(tag=%u,0x%016llx)\n",
                        tc->name, i, interp->tag[i], (unsigned long long) a,
                        dyn->tag[i], (unsigned long long) b);
                errs++;
            }
        }
    }
    if (tc->check_mmx && !harness_softfloat) {
        for (int i = 0; i < 8; i++) {
            if (interp->mm[i] != dyn->mm[i]) {
                fprintf(stderr, "  FAIL [%s]: MM[%d] mismatch interp=0x%016llx dyn=0x%016llx\n",
                        tc->name, i, (unsigned long long) interp->mm[i], (unsigned long long) dyn->mm[i]);
                errs++;
            }
        }
    }
    if (tc->out_len > 0 && memcmp(interp_mem, dyn_mem, tc->out_len) != 0) {
        fprintf(stderr, "  FAIL [%s]: RAM output mismatch at 0x%08x (%u bytes)\n",
                tc->name, tc->out_phys, tc->out_len);
        /* The first differing words of each region (a run of shown
           words, then the next one at least 64 KB past the last shown) */
        int      shown = 0, diffs = 0, in_run = 0;
        uint32_t last = 0;
        for (uint32_t i = 0; i + 4 <= tc->out_len; i += 4) {
            uint32_t a, b;
            memcpy(&a, interp_mem + i, 4);
            memcpy(&b, dyn_mem + i, 4);
            if (a != b) {
                diffs++;
                if (in_run >= 8 && i - last >= 0x10000)
                    in_run = 0;
                if (in_run < 8 && shown < 32) {
                    in_run++;
                    last = i;
                    char what[200] = "";
                    if (tc->describe)
                        tc->describe(i, what, sizeof(what));
                    fprintf(stderr, "    +0x%02x: interp=0x%08x dyn=0x%08x %s\n", i, a, b, what);
                    shown++;
                }
            }
        }
        if (diffs > shown)
            fprintf(stderr, "    ... %d differing words in all\n", diffs);
        if (harness_verbose && tc->describe)
            summarize_diffs(tc, interp_mem, dyn_mem);
        (void) last;
        errs++;
    }
    return errs;
}

/* Passes per case. The dynarec marks a block the first time it reaches it,
   recompiles it (running it through the interpreter's handlers) the second
   time and runs the recompiled code only from the third time on, so code a
   case runs once is only checked as recompiled code from pass 3. Pass 1 starts
   from a hard reset and a flushed code cache; later passes soft-reset, keep the
   code cache and invalidate the pages the guest changed in the pass before
   (its stores into code, which the host-side reload of the case does not
   mark). The interpreter runs the same passes so both sides see the same
   reset sequence. */
int harness_dyn_passes = 3;
int harness_pass       = 0;

static uint8_t *pass_end_ram = NULL;

static uint64_t
run_passes(const validate_case_t *tc, int use_dynarec, guest_state_snapshot_t *snap, uint8_t *out)
{
    const size_t ram_bytes = (size_t) mem_size * 1024u;
    uint64_t     cyc       = 0;

    if (!pass_end_ram)
        pass_end_ram = malloc(ram_bytes);

    for (int pass = 0; pass < harness_dyn_passes; pass++) {
        harness_pass            = pass;
        harness_keep_code_cache = (pass > 0);
        harness_reset_state();
        tc->setup();
        harness_keep_code_cache = 0;
        if (pass > 0) {
            const uint8_t *now = harness_ram_ptr(0);
            for (size_t pg = 0; pg < ram_bytes; pg += 0x1000) {
                if (memcmp(now + pg, pass_end_ram + pg, 0x1000))
                    mem_invalidate_range((uint32_t) pg, (uint32_t) pg + 0xfff);
            }
        }
        cyc = harness_run(use_dynarec, harness_max_cycles ? harness_max_cycles : tc->max_cycles);
        if (pass + 1 < harness_dyn_passes)
            memcpy(pass_end_ram, harness_ram_ptr(0), ram_bytes);
    }
    harness_capture_state(snap);
    if (tc->out_len)
        memcpy(out, harness_ram_ptr(tc->out_phys), tc->out_len);
    return cyc;
}

const char *harness_only = NULL;
const char *harness_dump_dir = NULL;
int         harness_verbose  = 0;
int         harness_strict   = 0;
int         harness_sf_nosplit = 0;
uint64_t    harness_max_cycles = 0;

static void
dump_window(const validate_case_t *tc, const char *side, const uint8_t *mem)
{
    char  path[1024];
    FILE *f;

    snprintf(path, sizeof(path), "%s/%s.%s.%s.bin", harness_dump_dir, tc->name,
             harness_softfloat ? "sf" : "default", side);
    f = fopen(path, "wb");
    if (!f) {
        fprintf(stderr, "  cannot write %s\n", path);
        return;
    }
    fwrite(mem, 1, tc->out_len, f);
    fclose(f);
}

static int
run_case(const validate_case_t *tc, const char **cur_cpu, uint8_t *interp_mem, uint8_t *dyn_mem)
{
    guest_state_snapshot_t snap_interp, snap_dyn;

    if (!*cur_cpu || strcmp(*cur_cpu, tc->cpu_family) != 0) {
        harness_init_machine(tc->cpu_family, 16);
        *cur_cpu = tc->cpu_family;
    }

    /* 1. Run under reference interpreter, 2. under the dynarec: the same
       passes each, the state of the last one compared */
    uint64_t cyc_interp = run_passes(tc, 0, &snap_interp, interp_mem);
    uint64_t cyc_dyn    = run_passes(tc, 1, &snap_dyn, dyn_mem);

    int errs = compare_snapshots(tc, &snap_interp, interp_mem, &snap_dyn, dyn_mem);
    if (harness_dump_dir) {
        dump_window(tc, "interp", interp_mem);
        dump_window(tc, "dyn", dyn_mem);
    }
    /* Extra semantic sanity assertions on key fault/FPU tests */
    if (errs == 0 && strcmp(tc->name, "pm32_paging_pf") == 0) {
        uint32_t cr2;
        memcpy(&cr2, dyn_mem + 12, 4);
        if (cr2 != 0x00400123u) {
            fprintf(stderr, "  FAIL [%s]: expected CR2=0x00400123, got 0x%08x\n", tc->name, cr2);
            errs++;
        }
    }
    if (errs == 0 && strcmp(tc->name, "pm32_x87_fpu") == 0) {
        uint32_t ovf, nanv;
        memcpy(&ovf, dyn_mem + 0x20, 4);
        memcpy(&nanv, dyn_mem + 0x24, 4);
        if (ovf != 0x80000000u || nanv != 0x80000000u) {
            fprintf(stderr, "  FAIL [%s]: expected indefinite 0x80000000 for overflow/NaN, got 0x%08x/0x%08x\n",
                    tc->name, ovf, nanv);
            errs++;
        }
    }
    if (errs == 0 && strcmp(tc->name, "v86_mode") == 0) {
        uint32_t v86_eflags;
        memcpy(&v86_eflags, dyn_mem + 8, 4);
        if ((v86_eflags & 0x00020000u) == 0) {
            fprintf(stderr, "  FAIL [%s]: expected VM=1 in pushed EFLAGS, got 0x%08x\n", tc->name, v86_eflags);
            errs++;
        }
    }
    if (tc->post_check) {
        errs += tc->post_check(tc, "interp", interp_mem);
        errs += tc->post_check(tc, "dyn", dyn_mem);
    }

    if (!errs)
        printf("  PASS [%-22s] cpu=%-11s interp_cyc=%-7llu dyn_cyc=%-7llu\n",
               tc->name, tc->cpu_family,
               (unsigned long long) cyc_interp, (unsigned long long) cyc_dyn);
    return errs;
}

/* Which x87 instructions the recompiler compiled (codegen.c,
   CODEGEN_X87_STATS): with the softfloat FPU, every one that ran in a block
   and that the recompiler has a compiled form of must have been compiled at
   least once, so a recompiler table that misses one (a bad merge of the
   escape tables) fails here rather than passing as interpreted code. Known
   compiled forms: those sf_jit_lookup knows for the handler, and the ones
   named with --expect-compiled (register forms with an op of their own). */
typedef int (*harness_opfn_t)(uint32_t fetchdat);
extern uint32_t                    codegen_x87_stats[2][0x1000];
extern const harness_opfn_t       *x86_dynarec_opcodes_d8_a32, *x86_dynarec_opcodes_d9_a32, *x86_dynarec_opcodes_da_a32,
                                  *x86_dynarec_opcodes_db_a32, *x86_dynarec_opcodes_dc_a32, *x86_dynarec_opcodes_dd_a32,
                                  *x86_dynarec_opcodes_de_a32, *x86_dynarec_opcodes_df_a32;
extern const void                 *sf_jit_lookup(harness_opfn_t handler);
const char                        *harness_expect_compiled = NULL;
int                                harness_x87_stats       = 0;

/* "dd/2" (a memory form, both operand sizes), "ddd1" or "d9c0-d9c7" */
static int
x87_expected(int i)
{
    const char *p = harness_expect_compiled;
    const int   op = i & 0x7ff;

    while (p && *p) {
        unsigned esc, lo, hi, reg;
        int      n = 0;

        if (sscanf(p, "%2x/%1u%n", &esc, &reg, &n) == 2 && n == 4) {
            if (op == (int) (((esc & 7) << 8) | (reg << 3)))
                return 1;
        } else if (sscanf(p, "%4x-%4x%n", &lo, &hi, &n) == 2 && n == 9) {
            if ((op >= (int) (lo & 0x7ff)) && (op <= (int) (hi & 0x7ff)) && ((op & 0xff) >= 0xc0))
                return 1;
        } else if (sscanf(p, "%4x%n", &lo, &n) == 1 && n == 4) {
            if (op == (int) (lo & 0x7ff))
                return 1;
        } else {
            fprintf(stderr, "bad --expect-compiled entry at '%s'\n", p);
            exit(1);
        }
        p += n;
        if (*p == ',')
            p++;
    }
    return 0;
}

static int
check_x87_compiled(void)
{
    const harness_opfn_t *tables[8] = { x86_dynarec_opcodes_d8_a32, x86_dynarec_opcodes_d9_a32, x86_dynarec_opcodes_da_a32,
                                        x86_dynarec_opcodes_db_a32, x86_dynarec_opcodes_dc_a32, x86_dynarec_opcodes_dd_a32,
                                        x86_dynarec_opcodes_de_a32, x86_dynarec_opcodes_df_a32 };
    int                   errs      = 0;

    for (int i = 0; i < 0x1000; i++) {
        const uint32_t compiled = codegen_x87_stats[0][i], called = codegen_x87_stats[1][i];
        const int      esc = (i >> 8) & 7, modrm = i & 0xff;
        harness_opfn_t handler;

        if (!compiled && !called)
            continue;
        handler = tables[esc][((esc == 0) || (esc == 4)) ? (modrm >> 3) : modrm];
        if (harness_x87_stats)
            printf("  x87 %s %02x %s%02x: compiled %u, handler %u%s\n", (i & 0x800) ? "o32" : "o16", 0xd8 + esc,
                   (modrm < 0xc0) ? "/" : "", (modrm < 0xc0) ? (modrm >> 3) : modrm, compiled, called,
                   sf_jit_lookup(handler) ? " (sf_jit_lookup)" : "");
        if (!compiled && (sf_jit_lookup(handler) || x87_expected(i))) {
            fprintf(stderr, "  FAIL: x87 %s %02x %s%02x has a compiled form but was never compiled (%u times left to its handler)\n",
                    (i & 0x800) ? "o32" : "o16", 0xd8 + esc, (modrm < 0xc0) ? "/" : "",
                    (modrm < 0xc0) ? (modrm >> 3) : modrm, called);
            errs++;
        }
    }
    return errs;
}

/* --only: a comma-separated list of name substrings */
static int
name_selected(const char *name, const char *list)
{
    while (*list) {
        const char *end = strchr(list, ',');
        size_t      len = end ? (size_t) (end - list) : strlen(list);

        for (const char *p = name; len && *p; p++)
            if (!strncmp(p, list, len))
                return 1;
        if (!end)
            break;
        list = end + 1;
    }
    return 0;
}

int
dynarec_run_validation_suite(void)
{
    const size_t           n_base   = sizeof(g_validate_cases) / sizeof(g_validate_cases[0]);
    const size_t           n_all    = n_base + g_validate_cases_sf_count;
    const int              mode     = harness_softfloat ? VALIDATE_MODE_SF : VALIDATE_MODE_LEGACY;
    const validate_case_t *run[64];
    size_t                 n        = 0;
    uint32_t               max_out  = 1;
    int                    failures = 0;
    const char            *cur_cpu  = NULL;
    uint8_t               *interp_mem;
    uint8_t               *dyn_mem;

    for (size_t i = 0; i < n_all && n < sizeof(run) / sizeof(run[0]); i++) {
        const validate_case_t *tc = (i < n_base) ? &g_validate_cases[i] : &g_validate_cases_sf[i - n_base];

        if (tc->modes && !(tc->modes & mode))
            continue;
        if (harness_only && !name_selected(tc->name, harness_only))
            continue;
        run[n++] = tc;
        if (tc->out_len > max_out)
            max_out = tc->out_len;
    }
    interp_mem = malloc(max_out);
    dyn_mem    = malloc(max_out);

    printf("Running dynarec CPU validation suite (%zu tests, dynarec vs interpreter, %d passes, %s x87%s)...\n",
           n, harness_dyn_passes, harness_softfloat ? "softfloat" : "default",
           cpu_dyn_accurate_fpu_env ? ", accurate FPU environment" : "");
    memset(codegen_x87_stats, 0, sizeof(codegen_x87_stats));
    for (size_t i = 0; i < n; i++) {
        if (run_case(run[i], &cur_cpu, interp_mem, dyn_mem))
            failures++;
    }
    if ((harness_softfloat || harness_x87_stats) && check_x87_compiled()) {
        printf("  FAIL [x87 compiled forms]: see above\n");
        failures++;
        n++;
    }

    free(interp_mem);
    free(dyn_mem);
    printf("Validation summary: %zu/%zu passed\n", n - (size_t) failures, n);
    return failures ? 1 : 0;
}

/* --------------------------------------------------------------------------
 * Timing comparison (--timing)
 *
 * Not a pass/fail check of its own: it prints, for every timing case
 * (timing/t*.s, flat 32-bit code at 0x100000) and for the validation cases,
 * on each CPU of the list, the TSC each pass ended at under the interpreter
 * and under the recompiler, and a hash of the guest state after the last
 * pass. Two builds whose guest timing is the same print the same lines; the
 * output of one is diffed against the other's.
 * -------------------------------------------------------------------------- */
typedef struct timing_case_t {
    const char          *name;
    const unsigned char *code;
    size_t               len;
} timing_case_t;

#define TCASE(n, a, s) { #n, a, s },
static const timing_case_t g_timing_cases[] = { TIMING_CASES };
#undef TCASE

static const timing_case_t *cur_tcase;

static void
setup_timing_case(void)
{
    const int paging = !!strstr(cur_tcase->name, "invlpg") || !!strstr(cur_tcase->name, "mem_pages");

    harness_setup_pm32(0x00001000u, 0x00100000u, 0x00180000u, paging, 0, 0);
    memcpy(harness_ram_ptr(0x00100000u), cur_tcase->code, cur_tcase->len);
    /* The irq cases set up their own IDT for vector 0x20 */
    if (strstr(cur_tcase->name, "irq"))
        harness_timer_period = 1500;
}

#define TC_486 1 /* INVLPG, BSWAP, CMPXCHG, XADD */
#define TC_FPU 2
#define TC_MMX 4
#define TC_TSC 8

typedef struct timing_cpu_t {
    const char *family;
    int         has;
} timing_cpu_t;

static const timing_cpu_t g_timing_cpus[] = {
    { "i386dx",             0 },
    { "i486dx2",            TC_486 | TC_FPU },
    { "pentium_p54c",       TC_486 | TC_FPU | TC_TSC },
    { "pentium_p55c",       TC_486 | TC_FPU | TC_TSC | TC_MMX },
    { "k5_5k86",            TC_486 | TC_FPU | TC_TSC },
    { "k6_2",               TC_486 | TC_FPU | TC_TSC | TC_MMX },
    { "winchip2",           TC_486 | TC_FPU | TC_TSC | TC_MMX },
    { "cx6x86mx",           TC_486 | TC_FPU | TC_TSC | TC_MMX },
    { "pentiumpro",         TC_486 | TC_FPU | TC_TSC },
    { "pentium2_deschutes", TC_486 | TC_FPU | TC_TSC | TC_MMX },
};

static int
timing_case_needs(const char *n)
{
    int need = 0;

    if (strstr(n, "invlpg") || strstr(n, "muldiv") || strstr(n, "flags_misc"))
        need |= TC_486;
    if (strstr(n, "fld80") || strstr(n, "x87"))
        need |= TC_FPU;
    if (strstr(n, "mmx"))
        need |= TC_MMX;
    if (strstr(n, "rdtsc"))
        need |= TC_TSC;
    return need;
}

static uint64_t
timing_hash(void)
{
    guest_state_snapshot_t s;
    uint64_t               h = 1469598103934665603ull;
    const uint8_t         *p;

    harness_capture_state(&s);
#define HMIX(v) h = (h ^ (uint64_t) (v)) * 1099511628211ull
    for (int i = 0; i < 8; i++) {
        uint64_t st;
        memcpy(&st, &s.st[i], 8);
        HMIX(s.regs[i]);
        HMIX(st);
        HMIX(s.tag[i]);
        HMIX(s.mm[i]);
    }
    HMIX(s.eip);
    HMIX(s.eflags);
    HMIX(s.npxc);
    HMIX(s.npxs);
    HMIX(s.exit_code);
    HMIX(s.halted);
    if (harness_softfloat) {
        HMIX(s.sf_cwd);
        HMIX(s.sf_swd);
        HMIX(s.sf_tag);
        HMIX(s.sf_tos);
        for (int i = 0; i < 8; i++) {
            HMIX(s.sf_signif[i]);
            HMIX(s.sf_signexp[i]);
        }
    }
    p = harness_ram_ptr(0);
    for (uint32_t a = 0x00100000u; a < 0x00440000u; a += 8) {
        uint64_t v;
        memcpy(&v, p + a, 8);
        HMIX(v);
    }
#undef HMIX
    return h;
}

static void
timing_passes(void (*setup)(void), int use_dynarec, uint64_t max_cycles, uint64_t *tscs, uint64_t *hash, uint64_t *timer_hash)
{
    const size_t ram_bytes = (size_t) mem_size * 1024u;

    if (!pass_end_ram)
        pass_end_ram = malloc(ram_bytes);

    for (int pass = 0; pass < harness_dyn_passes; pass++) {
        /* The TSC goes on from pass to pass, as it does in a machine: the
           recompiler times its heuristics (the SMC cooldown) by it */
        const uint64_t tsc_was = tsc;

        harness_pass            = pass;
        harness_keep_code_cache = (pass > 0);
        harness_reset_state();
        setup();
        harness_keep_code_cache = 0;
        if (pass > 0) {
            const uint8_t *now = harness_ram_ptr(0);
            for (size_t pg = 0; pg < ram_bytes; pg += 0x1000) {
                if (memcmp(now + pg, pass_end_ram + pg, 0x1000))
                    mem_invalidate_range((uint32_t) pg, (uint32_t) pg + 0xfff);
            }
            tsc = tsc_was;
        }
        tscs[pass] = harness_run(use_dynarec, max_cycles);
        if (pass + 1 < harness_dyn_passes)
            memcpy(pass_end_ram, harness_ram_ptr(0), ram_bytes);
    }
    *hash       = timing_hash();
    *timer_hash = harness_timer_hash;
}

static void
timing_print(const char *name, const char *family, void (*setup)(void), uint64_t max_cycles)
{
    uint64_t ti[16], td[16], hi, hd, thi, thd;

    harness_init_machine(family, 16);
    timing_passes(setup, 0, max_cycles, ti, &hi, &thi);
    harness_init_machine(family, 16);
    timing_passes(setup, 1, max_cycles, td, &hd, &thd);

    printf("%-22s %-18s I:", name, family);
    for (int p = 0; p < harness_dyn_passes; p++)
        printf(" %llu", (unsigned long long) ti[p]);
    printf(" D:");
    for (int p = 0; p < harness_dyn_passes; p++)
        printf(" %llu", (unsigned long long) td[p]);
    printf(" h:%016llx %016llx%s", (unsigned long long) hi, (unsigned long long) hd, (hi != hd) ? " STATE-DIFF" : "");
    /* The TSCs of the last pass's timer runs, where the case has a timer */
    if (thi || thd)
        printf(" t:%016llx %016llx", (unsigned long long) thi, (unsigned long long) thd);
    printf("\n");
    fflush(stdout);
}

/* The validation cases, base and softfloat ones: the i-th, NULL past the
   last; *skip when it does not run in this FPU mode */
static const validate_case_t *
timing_validate_case(size_t i, int *skip)
{
    const size_t           n_base = sizeof(g_validate_cases) / sizeof(g_validate_cases[0]);
    const int              mode   = harness_softfloat ? VALIDATE_MODE_SF : VALIDATE_MODE_LEGACY;
    const validate_case_t *tc;

    if (i >= n_base + g_validate_cases_sf_count)
        return NULL;
    tc    = (i < n_base) ? &g_validate_cases[i] : &g_validate_cases_sf[i - n_base];
    *skip = tc->modes && !(tc->modes & mode);
    return tc;
}

/* Cases that only make sense on their own CPU: 3DNow!, and FERR#, which
   each CPU family signals at its own point */
static int
timing_own_cpu_only(const validate_case_t *tc)
{
    return strstr(tc->name, "3dnow") || strstr(tc->name, "ferr");
}

int
dynarec_run_timing_suite(const char *cpu_filter, const char *case_filter)
{
    const size_t           nc = sizeof(g_timing_cpus) / sizeof(g_timing_cpus[0]);
    const int              fpu_env = cpu_dyn_accurate_fpu_env;
    const validate_case_t *tc;
    int                    skip;

    if (harness_dyn_passes > 16)
        harness_dyn_passes = 16;
    for (size_t c = 0; c < nc; c++) {
        const timing_cpu_t *cpu = &g_timing_cpus[c];

        if (cpu_filter && strcmp(cpu_filter, cpu->family))
            continue;
        for (size_t i = 0; i < sizeof(g_timing_cases) / sizeof(g_timing_cases[0]); i++) {
            const int need = timing_case_needs(g_timing_cases[i].name);

            if ((need & cpu->has) != need)
                continue;
            if (case_filter && !strstr(g_timing_cases[i].name, case_filter))
                continue;
            /* The full code memory cases take minutes: only when asked for */
            if (strstr(g_timing_cases[i].name, "code_memory") && !(case_filter && strstr(case_filter, "code_memory")))
                continue;
            cur_tcase = &g_timing_cases[i];
            /* A "fpuenv" case needs the FPU's pointers recorded, whatever
               --fpu-env says */
            cpu_dyn_accurate_fpu_env = fpu_env || !!strstr(g_timing_cases[i].name, "fpuenv");
            timing_print(g_timing_cases[i].name, cpu->family, setup_timing_case,
                         strstr(g_timing_cases[i].name, "code_memory") ? 1500000000 : 20000000);
            cpu_dyn_accurate_fpu_env = fpu_env;
        }
        /* The validation cases on this CPU where it has what they need (the
           MMX ones on CPUs with MMX); the own-CPU-only ones on their CPU */
        for (size_t i = 0; (tc = timing_validate_case(i, &skip)); i++) {
            if (skip || (case_filter && !strstr(tc->name, case_filter)))
                continue;
            if (timing_own_cpu_only(tc) && strcmp(cpu->family, tc->cpu_family))
                continue;
            if ((strstr(tc->name, "x87") && !(cpu->has & TC_FPU)) || (tc->check_mmx && !(cpu->has & TC_MMX))
                || (!(cpu->has & TC_486) && strcmp(tc->name, "real_alu_flags")))
                continue;
            timing_print(tc->name, cpu->family, tc->setup, tc->max_cycles);
        }
    }
    /* Own-CPU-only cases whose CPU is not in the list (the 486 FERR# one) */
    for (size_t i = 0; (tc = timing_validate_case(i, &skip)); i++) {
        size_t c;

        if (skip || !timing_own_cpu_only(tc))
            continue;
        if ((cpu_filter && strcmp(cpu_filter, tc->cpu_family)) || (case_filter && !strstr(tc->name, case_filter)))
            continue;
        for (c = 0; c < nc; c++) {
            if (!strcmp(g_timing_cpus[c].family, tc->cpu_family))
                break;
        }
        if (c == nc)
            timing_print(tc->name, tc->cpu_family, tc->setup, tc->max_cycles);
    }
    return 0;
}

#include "dynarec_random.h"
