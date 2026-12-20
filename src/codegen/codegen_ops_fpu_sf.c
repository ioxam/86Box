/*
 * 86Box    A hypervisor and IBM PC system emulator that specializes in
 *          running old operating systems and software designed for IBM
 *          PC systems and compatibles from 1981 through fairly recent
 *          system designs based on the PCI bus.
 *
 *          This file is part of the 86Box distribution.
 *
 *          x87 instructions compiled for the softfloat FPU.
 *
 *          The softfloat FPU keeps its registers in fpu_state, 80 bits
 *          each, indexed through the stack top at run time: no IR register
 *          holds them, and the stack top of an instruction is not known
 *          when the block is compiled, as the interpreted softfloat
 *          instructions around it move it. These instructions reach the
 *          registers through LOAD_PTR_IDX and STORE_PTR_IDX, offset by the
 *          stack top they read.
 *
 *          Each does what its handler does in the common case, and changes
 *          the same state there; anything else, a pending exception or a
 *          register not tagged valid, goes to the handler
 *          (codegen_fpu_sf_handover).
 */
#include <stddef.h>
#include <stdint.h>
#include <86box/86box.h>
#include "cpu.h"
#include <86box/mem.h>
#include <86box/plat_unused.h>
#include "x86.h"
#include "x86_flags.h"
#include "x86seg_common.h"
#include "x86seg.h"
#include "386_common.h"
#include "x87_sf.h"
#include "x87.h"
#include "x87_timings.h"
#include "codegen.h"
#include "codegen_accumulate.h"
#include "codegen_backend.h"
#include "codegen_ir.h"
#include "codegen_ops.h"
#include "codegen_ops_helpers.h"

#ifdef CODEGEN_BACKEND_HAS_PTR_IDX

/* The 80-bit registers, 16 bytes apart: the significand, then the sign and
   exponent */
_Static_assert(sizeof(fpu_state.st_space[0]) == 16, "softfloat register size");
_Static_assert(offsetof(floatx80, signif) == 0, "softfloat significand");
_Static_assert(offsetof(floatx80, signExp) == 8, "softfloat sign and exponent");

/* The branch over the hand-over, to the instruction's own code when all is
   well: as codegen.c's guards (uop_GUARD_JZ_DEST), a cold region where the
   backend has one */
#    ifdef CODEGEN_BACKEND_HAS_COLD_REGION
#        define uop_SF_GUARD_JZ_DEST uop_CMP_IMM_JZ_DEST_COLD
#    else
#        define uop_SF_GUARD_JZ_DEST uop_CMP_IMM_JZ_DEST
#    endif

#    define SF_SIGNIF  ((void *) &fpu_state.st_space[0].signif)
#    define SF_SIGNEXP ((void *) &fpu_state.st_space[0].signExp)

/* FXCH ST(i): sf_FXCH_sti */
static uint32_t
ropFXCH_sf(UNUSED(codeblock_t *block), ir_data_t *ir, UNUSED(uint8_t opcode), uint32_t fetchdat, uint32_t op_32, uint32_t op_pc)
{
    const int i       = fetchdat & 7;
    int       jump_uop;

    /* Interpreted when the block has too few register versions left for it
       (REG_VERSION_MAX): it writes temp1 9 times, temp3 7, temp2 5,
       temp0 3, and the hand-over's registers once */
    if ((reg_last_version[IREG_GET_REG(IREG_temp1)] + 12 > REG_VERSION_MAX) ||
        (reg_last_version[IREG_GET_REG(IREG_temp3)] + 10 > REG_VERSION_MAX) ||
        (reg_last_version[IREG_GET_REG(IREG_temp2)] + 6 > REG_VERSION_MAX) ||
        (reg_last_version[IREG_GET_REG(IREG_temp0)] + 4 > REG_VERSION_MAX) ||
        (reg_last_version[IREG_GET_REG(IREG_temp0d)] + 2 > REG_VERSION_MAX) ||
        (reg_last_version[IREG_GET_REG(IREG_temp1d)] + 2 > REG_VERSION_MAX) ||
        (reg_last_version[IREG_GET_REG(IREG_pc)] + 2 > REG_VERSION_MAX) ||
        (reg_last_version[IREG_GET_REG(IREG_oldpc)] + 2 > REG_VERSION_MAX) ||
        (reg_last_version[IREG_GET_REG(IREG_op32)] + 2 > REG_VERSION_MAX) ||
        (reg_last_version[IREG_GET_REG(IREG_rm_mod_reg)] + 2 > REG_VERSION_MAX) ||
        (reg_last_version[IREG_GET_REG(IREG_fpu_op)] + 2 > REG_VERSION_MAX) ||
        (reg_last_version[IREG_GET_REG(IREG_fpu_CS)] + 2 > REG_VERSION_MAX) ||
        (reg_last_version[IREG_GET_REG(IREG_fpu_cs)] + 2 > REG_VERSION_MAX) ||
        (reg_last_version[IREG_GET_REG(IREG_fpu_pc)] + 2 > REG_VERSION_MAX))
        return 0;

    uop_FP_ENTER(ir);

    /* temp0 = ST(0)'s physical register, the stack top; temp2 = ST(i)'s */
    uop_MOVZX_REG_PTR_8(ir, IREG_temp0, &fpu_state.tos);
    uop_ADD_IMM(ir, IREG_temp2, IREG_temp0, i);
    uop_AND_IMM(ir, IREG_temp2, IREG_temp2, 7);

    /* To the handler unless both registers are tagged valid (00b, as the
       softfloat FPU tags every register it stores to), ES is clear
       (FPU_check_pending_exceptions) and IGNNE# is not asserted, which the
       handler would drop: then the handler's tags, IGNNE# and the
       registers it notes written (x87_sf_written, read only by the legacy
       FPU's bridge, x87_sf_to_legacy) stay as they are. temp3 gathers the
       conditions. A shift by 2r is made as two by r */
    uop_MOVZX_REG_PTR_16(ir, IREG_temp1, &fpu_state.tag);
    uop_SHR(ir, IREG_temp3, IREG_temp1, IREG_temp0);
    uop_SHR(ir, IREG_temp3, IREG_temp3, IREG_temp0);
    uop_SHR(ir, IREG_temp1, IREG_temp1, IREG_temp2);
    uop_SHR(ir, IREG_temp1, IREG_temp1, IREG_temp2);
    uop_OR(ir, IREG_temp3, IREG_temp3, IREG_temp1);
    uop_AND_IMM(ir, IREG_temp3, IREG_temp3, 3);
    uop_MOVZX_REG_PTR_16(ir, IREG_temp1, &fpu_state.swd);
    uop_AND_IMM(ir, IREG_temp1, IREG_temp1, FPU_SW_Summary);
    uop_OR(ir, IREG_temp3, IREG_temp3, IREG_temp1);
    uop_MOV_REG_PTR(ir, IREG_temp1, &fpu_ignne);
    uop_OR(ir, IREG_temp3, IREG_temp3, IREG_temp1);
    codegen_accumulate_flush(ir);
    jump_uop = uop_SF_GUARD_JZ_DEST(ir, IREG_temp3, 0);
    codegen_fpu_sf_handover(ir, fetchdat, op_32, op_pc - 1, NULL);
    uop_set_jump_dest(ir, jump_uop);

    /* The hand-over's call leaves no temporary: the registers again */
    uop_MOVZX_REG_PTR_8(ir, IREG_temp0, &fpu_state.tos);
    uop_ADD_IMM(ir, IREG_temp2, IREG_temp0, i);
    uop_AND_IMM(ir, IREG_temp2, IREG_temp2, 7);

    /* No cycles: the recompiler's handlers take none (CLOCK_CYCLES_FPU
       is nothing in 386_dynarec_ops.c), the block's timing model prices
       the instruction */

    /* clear_C1() */
    uop_MOVZX_REG_PTR_16(ir, IREG_temp1, &fpu_state.swd);
    uop_AND_IMM(ir, IREG_temp1, IREG_temp1, ~FPU_SW_C1 & 0xffff);
    uop_STORE_PTR_REG(ir, &fpu_state.swd, IREG_temp1, 2);

    /* The swap, 16 bytes a register: each copied whole, as the handler's
       FPU_save_regi does */
    uop_SHL_IMM(ir, IREG_temp1, IREG_temp0, 4);
    uop_SHL_IMM(ir, IREG_temp3, IREG_temp2, 4);
#    ifdef CODEGEN_BACKEND_HAS_SWAP16
    uop_SWAP_PTR_IDX16(ir, (void *) &fpu_state.st_space[0], IREG_temp1, IREG_temp3);
#    else
    uop_LOAD_PTR_IDX(ir, IREG_temp0_Q, SF_SIGNIF, IREG_temp1, 8);
    uop_LOAD_PTR_IDX(ir, IREG_temp1_Q, SF_SIGNIF, IREG_temp3, 8);
    uop_STORE_PTR_IDX(ir, SF_SIGNIF, IREG_temp1, IREG_temp1_Q, 8);
    uop_STORE_PTR_IDX(ir, SF_SIGNIF, IREG_temp3, IREG_temp0_Q, 8);
    uop_LOAD_PTR_IDX(ir, IREG_temp0, SF_SIGNEXP, IREG_temp1, 2);
    uop_LOAD_PTR_IDX(ir, IREG_temp2, SF_SIGNEXP, IREG_temp3, 2);
    uop_STORE_PTR_IDX(ir, SF_SIGNEXP, IREG_temp1, IREG_temp2, 2);
    uop_STORE_PTR_IDX(ir, SF_SIGNEXP, IREG_temp3, IREG_temp0, 2);
#    endif

    return op_pc;
}

/* The guard of a compiled call to a handler's core: to the handler with ES
   set (FPU_check_pending_exceptions) or IGNNE# asserted, which its check
   would drop. The branch over the hand-over, for uop_set_jump_dest */
static int
sf_guard_pending(ir_data_t *ir)
{
    uop_MOVZX_REG_PTR_16(ir, IREG_temp1, &fpu_state.swd);
    uop_AND_IMM(ir, IREG_temp1, IREG_temp1, FPU_SW_Summary);
    uop_MOV_REG_PTR(ir, IREG_temp3, &fpu_ignne);
    uop_OR(ir, IREG_temp3, IREG_temp3, IREG_temp1);
    codegen_accumulate_flush(ir);
    return uop_SF_GUARD_JZ_DEST(ir, IREG_temp3, 0);
}

/* An arithmetic instruction (FADD, FMUL, FSUB, FSUBR, FDIV, FDIVR in every
   form, FSQRT): its handler's core called from the block (sf_jit_lookup),
   past the checks and the operand fetch the block makes itself. A memory
   operand is loaded by the block, at its address, after the segment checks
   the handler makes, and handed to the core in sf_jit_operand */
static uint32_t
ropFARITH_sf(codeblock_t *block, ir_data_t *ir, UNUSED(uint8_t opcode), uint32_t fetchdat, uint32_t op_32, uint32_t op_pc)
{
    const sf_jit_op_t *op = sf_jit_lookup(codegen_fpu_handler);
    x86seg            *target_seg = NULL;
    int                jump_uop;

    if (!op)
        return 0;
    if ((reg_last_version[IREG_GET_REG(IREG_temp0)] + 4 > REG_VERSION_MAX) ||
        (reg_last_version[IREG_GET_REG(IREG_temp1)] + 4 > REG_VERSION_MAX) ||
        (reg_last_version[IREG_GET_REG(IREG_temp3)] + 4 > REG_VERSION_MAX) ||
        (reg_last_version[IREG_GET_REG(IREG_temp0d)] + 2 > REG_VERSION_MAX) ||
        (reg_last_version[IREG_GET_REG(IREG_eaaddr)] + 16 > REG_VERSION_MAX) ||
        (reg_last_version[IREG_GET_REG(IREG_ea_seg)] + 2 > REG_VERSION_MAX) ||
        (reg_last_version[IREG_GET_REG(IREG_pc)] + 2 > REG_VERSION_MAX) ||
        (reg_last_version[IREG_GET_REG(IREG_oldpc)] + 4 > REG_VERSION_MAX) ||
        (reg_last_version[IREG_GET_REG(IREG_op32)] + 2 > REG_VERSION_MAX) ||
        (reg_last_version[IREG_GET_REG(IREG_rm_mod_reg)] + 2 > REG_VERSION_MAX) ||
        (reg_last_version[IREG_GET_REG(IREG_fpu_op)] + 4 > REG_VERSION_MAX) ||
        (reg_last_version[IREG_GET_REG(IREG_fpu_CS)] + 4 > REG_VERSION_MAX) ||
        (reg_last_version[IREG_GET_REG(IREG_fpu_cs)] + 4 > REG_VERSION_MAX) ||
        (reg_last_version[IREG_GET_REG(IREG_fpu_pc)] + 4 > REG_VERSION_MAX))
        return 0;

    uop_FP_ENTER(ir);
    if (!op->size) {
        jump_uop = sf_guard_pending(ir);
        codegen_fpu_sf_handover(ir, fetchdat, op_32, op_pc - 1, NULL);
        uop_set_jump_dest(ir, jump_uop);
        codegen_fpu_sf_record(ir, NULL);
        uop_LOAD_FUNC_ARG_IMM(ir, 0, fetchdat);
        uop_CALL_FUNC(ir, op->fn);
        return op_pc;
    }

    uop_MOV_IMM(ir, IREG_oldpc, cpu_state.oldpc);
    op_pc--;
    target_seg = codegen_generate_ea(ir, op_ea_seg, fetchdat, op_ssegs, &op_pc, op_32, 0);
    jump_uop   = sf_guard_pending(ir);
    codegen_fpu_sf_handover(ir, fetchdat, op_32, op_pc, target_seg);
    uop_set_jump_dest(ir, jump_uop);
    codegen_check_seg_read(block, ir, target_seg);
    CHECK_SEG_LIMITS(block, ir, target_seg, IREG_eaaddr, op->size - 1);
    if (op->size == 8) {
        uop_MEM_LOAD_DOUBLE(ir, IREG_temp0_D, ireg_seg_base(target_seg), IREG_eaaddr);
        uop_STORE_PTR_REG(ir, &sf_jit_operand, IREG_temp0_D, 8);
    } else if (op->size == 4) {
        uop_MEM_LOAD_REG(ir, IREG_temp0, ireg_seg_base(target_seg), IREG_eaaddr);
        uop_STORE_PTR_REG(ir, &sf_jit_operand, IREG_temp0, 4);
    } else {
        uop_MEM_LOAD_REG(ir, IREG_temp0_W, ireg_seg_base(target_seg), IREG_eaaddr);
        uop_MOVZX(ir, IREG_temp0, IREG_temp0_W);
        uop_STORE_PTR_REG(ir, &sf_jit_operand, IREG_temp0, 4);
    }
    codegen_fpu_sf_record(ir, target_seg);
    uop_LOAD_FUNC_ARG_IMM(ir, 0, fetchdat);
    uop_CALL_FUNC(ir, op->fn);
    return op_pc + 1;
}

/* D8, DA, DC and DE: every entry tries ropFARITH_sf, which leaves the
   compares and the rest to their handlers */
#    define R8(x) x, x, x, x, x, x, x, x
#    define R64(x) R8(x), R8(x), R8(x), R8(x), R8(x), R8(x), R8(x), R8(x)
RecompOpFn recomp_opcodes_sf[512] = { R64(ropFARITH_sf), R64(ropFARITH_sf), R64(ropFARITH_sf), R64(ropFARITH_sf),
                                      R64(ropFARITH_sf), R64(ropFARITH_sf), R64(ropFARITH_sf), R64(ropFARITH_sf) };

RecompOpFn recomp_opcodes_d9_sf[512] = {
    [0x0c8] = ropFXCH_sf, [0x0c9] = ropFXCH_sf, [0x0ca] = ropFXCH_sf, [0x0cb] = ropFXCH_sf,
    [0x0cc] = ropFXCH_sf, [0x0cd] = ropFXCH_sf, [0x0ce] = ropFXCH_sf, [0x0cf] = ropFXCH_sf,
    [0x1c8] = ropFXCH_sf, [0x1c9] = ropFXCH_sf, [0x1ca] = ropFXCH_sf, [0x1cb] = ropFXCH_sf,
    [0x1cc] = ropFXCH_sf, [0x1cd] = ropFXCH_sf, [0x1ce] = ropFXCH_sf, [0x1cf] = ropFXCH_sf,
    [0x0fa] = ropFARITH_sf, [0x1fa] = ropFARITH_sf, /* FSQRT */
};

#endif
