/*
 * x87 validation cases aimed at the softfloat FPU (fpu_softfloat = 1, the
 * --softfloat option), run in the default FPU mode too.
 *
 * Each case is one guest program: a body of x87 sequences run once for every
 * control word of a table (4 rounding modes x 3 precisions x 3 exception
 * masks: all masked, all but PE unmasked, all unmasked) and then once more
 * as a tail that leaves its final FPU state in place for the snapshot. Every
 * step stores the status word (FNSTSW m16) and its results into an output
 * area, and groups of sequences end with FNSAVE, so the interpreter and the
 * recompiler are compared on every intermediate status word, every result
 * and every 80-bit register, not only on the final state.
 *
 * CR0.NE is set (except in the FERR# cases): an unmasked exception is
 * reported as #MF at the next waiting instruction. The #MF handler logs the faulting EIP and the status word,
 * clears the exceptions (FNCLEX) and returns to the instruction, which then
 * runs. Any other unexpected exception ends the case with exit code
 * 0x80 + vector. Paging is on; page 0x400000 is not present: the fault case
 * takes #PF there and its handler logs FNSAVE, CR2, the error code and EIP,
 * and resumes after the faulting instruction. (In the first of several
 * passes the page is present, so the faulting instructions are compiled.)
 *
 * The FPU instruction and operand pointers (FIP, FCS/FOP, FOO, FOS) are
 * recorded by the recompiler only with cpu_dyn_accurate_fpu_env (--fpu-env);
 * without it the guest zeroes them in every FNSAVE/FNSTENV image it keeps.
 *
 * Layout (physical = linear):
 *   0x001000 GDT, 0x002000 IDT, 0x020000 page tables
 *   0x100000 code
 *   0x1c0000 #MF handler, 0x1c0100 #PF handler, 0x1c1000 unexpected-vector stubs
 *   stack below 0x1f0000
 *   0x200000 constants and the control word table (EBX)
 *   0x300000 #MF log, 0x3c0000 #PF log, 0x3ff000 log pointers and resume EIP
 *   0x400000 not present (EDI points at it)
 *   0x401000 output, one stride per control word (ESI)
 * The compared window is 0x300000 to the end of RAM.
 */
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "dynarec_harness.h"
#include "dynarec_validate.h"

extern int cpu_dyn_accurate_fpu_env;

#define SF_GDT        0x00001000u
#define SF_IDT        0x00002000u
#define SF_CODE       0x00100000u
#define SF_CODE_END   0x001c0000u
#define SF_MF_HANDLER 0x001c0000u
#define SF_PF_HANDLER 0x001c0100u
#define SF_UNEXP      0x001c1000u
#define SF_STACK      0x001f0000u
#define SF_POOL       0x00200000u
#define SF_POOL_END   0x00300000u
#define SF_WIN        0x00300000u
#define SF_MF_LOG     0x00300000u
#define SF_MF_END     0x003c0000u
#define SF_PF_LOG     0x003c0000u
#define SF_PF_END     0x003fe000u
#define SF_MF_PTR     0x003ff000u
#define SF_PF_PTR     0x003ff004u
#define SF_RESUME     0x003ff008u
#define SF_UNEXP_ESP0 0x003ff010u /* [ESP], [ESP+4] at an unexpected exception */
#define SF_UNEXP_ESP4 0x003ff014u
#define SF_FERR_COUNT 0x003ff018u /* IRQ 13 raised by FERR# (harness_ferr_count) */
#define SF_GUARD      0x003ffff0u /* the bytes below SF_FAULT_PAGE, which a straddling store must not write */
#define SF_FAULT_PAGE 0x00400000u
#define SF_OUT        0x00401000u
#define SF_WIN_END    0x01000000u

#define SF_MF_ENTRY   8u
#define SF_PF_ENTRY   128u

#define SF_MAX_CYCLES 1000000000ull

enum { R_EAX = 0, R_ECX, R_EDX, R_EBX, R_ESP, R_EBP, R_ESI, R_EDI };

/* --------------------------------------------------------------------------
 * Emitter state
 * -------------------------------------------------------------------------- */
static x86_buf_t g_b;
static uint32_t  g_o;      /* output offset in the current iteration (ESI) */
static int       g_tail;   /* emitting the tail copy of the body */
static int       g_seq;    /* sequences since the last FNSAVE */
static uint32_t  g_pool;   /* next free constant (EBX offset) */

#define SF_NCW 36
static uint16_t g_cw[SF_NCW];
static uint32_t g_cw_off;
static int      g_tail_cw;
static uint32_t g_stride;

typedef struct sf_label_t {
    uint32_t o;
    char     what[56];
} sf_label_t;
static sf_label_t *g_labels;
static int         g_nlabels;
static int         g_labels_cap;

/* The #PF checks of the fault case: per faulting instruction of the body,
   where its before-image is and the CR2 it must give */
#define SF_MAX_FAULTS 64
static uint32_t    g_fault_before[SF_MAX_FAULTS];
static uint32_t    g_fault_cr2[SF_MAX_FAULTS];     /* lowest CR2 accepted */
static uint32_t    g_fault_cr2_hi[SF_MAX_FAULTS];  /* highest */
static uint32_t    g_fault_eip[2][SF_MAX_FAULTS]; /* loop body, tail */
static const char *g_fault_name[SF_MAX_FAULTS];
static int         g_nfaults;
static int         g_ntail_faults;

static void
e8(uint8_t v)
{
    xb_u8(&g_b, v);
}

static void
e32(uint32_t v)
{
    xb_u32(&g_b, v);
}

static void
r2(uint8_t a, uint8_t b)
{
    e8(a);
    e8(b);
}

/* A sequence starts a block of its own: JMP $+2, which ends the block
   (opJMP_r8: CPU_BLOCK_END), flags untouched. In a long block the softfloat recompiler runs out of IR
   register versions (REG_VERSION_MAX) after a few x87 instructions and calls
   the handlers for the rest (ropFARITH_sf, ropFXCH_sf), so without this most
   of a sequence would never run as compiled code. */
static void
label(const char *fmt, ...)
{
    va_list ap;

    if (!harness_sf_nosplit) {
        e8(0xeb);
        e8(0x00);
    }
    if (g_tail)
        return;
    if (g_nlabels == g_labels_cap) {
        g_labels_cap = g_labels_cap ? g_labels_cap * 2 : 1024;
        g_labels     = realloc(g_labels, (size_t) g_labels_cap * sizeof(*g_labels));
    }
    g_labels[g_nlabels].o = g_o;
    va_start(ap, fmt);
    vsnprintf(g_labels[g_nlabels].what, sizeof(g_labels[0].what), fmt, ap);
    va_end(ap);
    g_nlabels++;
}

/* opc /reg [base + disp32] */
static void
m_op(uint8_t opc, int reg, int base, uint32_t disp)
{
    e8(opc);
    e8((uint8_t) (0x80 | (reg << 3) | base));
    e32(disp);
}

/* 0F opc /reg [base + disp32] */
static void
m_op0f(uint8_t opc, int reg, int base, uint32_t disp)
{
    e8(0x0f);
    m_op(opc, reg, base, disp);
}

/* An operand from the constant pool ([EBX + off]) */
static void
i_op(uint8_t opc, int reg, uint32_t off)
{
    m_op(opc, reg, R_EBX, off);
}

/* A result into the output area ([ESI + o]), size bytes */
static void
o_op(uint8_t opc, int reg, uint32_t size)
{
    m_op(opc, reg, R_ESI, g_o);
    g_o += size;
}

#define FLD32(c)   i_op(0xd9, 0, (c))
#define FLD64(c)   i_op(0xdd, 0, (c))
#define FLD80(c)   i_op(0xdb, 5, (c))
#define FILD16(c)  i_op(0xdf, 0, (c))
#define FILD32(c)  i_op(0xdb, 0, (c))
#define FILD64(c)  i_op(0xdf, 5, (c))
#define SW()       o_op(0xdd, 7, 2)  /* FNSTSW m16 */
#define FST32()    o_op(0xd9, 2, 4)
#define FSTP32()   o_op(0xd9, 3, 4)
#define FST64()    o_op(0xdd, 2, 8)
#define FSTP64()   o_op(0xdd, 3, 8)
#define FSTP80()   o_op(0xdb, 7, 10)
#define FIST16()   o_op(0xdf, 2, 2)
#define FISTP16()  o_op(0xdf, 3, 2)
#define FIST32()   o_op(0xdb, 2, 4)
#define FISTP32()  o_op(0xdb, 3, 4)
#define FISTP64()  o_op(0xdf, 7, 8)
#define FLDCW_CUR() r2(0xd9, 0x2a) /* FLDCW [EDX] */
#define FWAIT()    e8(0x9b)
#define FNCLEX()   r2(0xdb, 0xe2)
#define FNINIT()   r2(0xdb, 0xe3)

/* Zero the pointer fields (offsets 12-27) of a 32-bit FNSAVE/FNSTENV image
   at [base + o]: the recompiler records them only with
   cpu_dyn_accurate_fpu_env */
static int g_scrub_ptrs; /* the fault case with --fpu-env, unless --strict */

static void
scrub_env(int base, uint32_t o)
{
    if (cpu_dyn_accurate_fpu_env && !g_scrub_ptrs)
        return;
    for (int k = 0; k < 4; k++) {
        e8(0xc7);
        e8((uint8_t) (0x80 | base));
        e32(o + 12 + 4 * k);
        e32(0);
    }
}

/* FNSAVE, kept; the FPU is then as FNINIT leaves it */
static void
fnsave_o(void)
{
    uint32_t o = g_o;
    o_op(0xdd, 6, 108);
    scrub_env(R_ESI, o);
}

/* FNSAVE + FRSTOR: the whole state kept, and in place again */
static void
dump(void)
{
    uint32_t o = g_o;
    fnsave_o();
    m_op(0xdd, 4, R_ESI, o);
}

/* FNSTENV (which masks every exception) and the iteration's control word again */
static void
fnstenv_o(void)
{
    uint32_t o = g_o;
    o_op(0xd9, 6, 28);
    scrub_env(R_ESI, o);
    FLDCW_CUR();
}

static void
save_reset(void)
{
    fnsave_o();
    FLDCW_CUR();
    g_seq = 0;
}

/* Every register empty, whatever TOP is; the status word unchanged */
static void
ffree_all(void)
{
    for (int i = 0; i < 8; i++)
        r2(0xdd, (uint8_t) (0xc0 + i));
}

static void
seq_end(int every)
{
    if (++g_seq >= every)
        save_reset();
}

/* The end of the body: its state is saved, except in the tail, which leaves
   it for the final snapshot */
static void
body_end(void)
{
    if (!g_tail)
        save_reset();
    g_seq = 0;
}

/* The status word as SAHF and TEST see it, 10 bytes: SETB, SETE, SETP, SETA,
   TEST AH,45h/SETZ, TEST AH,05h/SETNZ, AX, then a branch on C3 that counts */
static void
flags_out(void)
{
    const uint32_t o = g_o;

    r2(0xdf, 0xe0); /* FNSTSW AX */
    e8(0x9e);       /* SAHF */
    m_op0f(0x92, 0, R_ESI, o + 0); /* SETB */
    m_op0f(0x94, 0, R_ESI, o + 1); /* SETE */
    m_op0f(0x9a, 0, R_ESI, o + 2); /* SETP */
    m_op0f(0x97, 0, R_ESI, o + 3); /* SETA */
    e8(0xf6); e8(0xc4); e8(0x45);  /* TEST AH, 45h */
    m_op0f(0x94, 0, R_ESI, o + 4); /* SETZ */
    e8(0xf6); e8(0xc4); e8(0x05);  /* TEST AH, 05h */
    m_op0f(0x95, 0, R_ESI, o + 5); /* SETNZ */
    e8(0x66); m_op(0x89, R_EAX, R_ESI, o + 6); /* MOV [o+6], AX */
    e8(0xf6); e8(0xc4); e8(0x40);  /* TEST AH, 40h */
    r2(0x74, 0x07);                /* JZ over the ADD */
    m_op(0x80, 0, R_ESI, o + 8);   /* ADD BYTE [o+8], 1 */
    e8(0x01);
    g_o += 10;
}

/* --------------------------------------------------------------------------
 * Constants
 * -------------------------------------------------------------------------- */
static uint32_t
pool_alloc(uint32_t n, uint32_t align)
{
    uint32_t off;

    g_pool = (g_pool + align - 1) & ~(align - 1);
    off    = g_pool;
    g_pool += n;
    if (SF_POOL + g_pool > SF_POOL_END) {
        fprintf(stderr, "ERROR: softfloat case constant pool overflow\n");
        exit(1);
    }
    return off;
}

static uint32_t
c16(uint16_t v)
{
    uint32_t off = pool_alloc(2, 2);
    harness_mem_w16(SF_POOL + off, v);
    return off;
}

static uint32_t
c32(uint32_t v)
{
    uint32_t off = pool_alloc(4, 4);
    harness_mem_w32(SF_POOL + off, v);
    return off;
}

static uint32_t
c64(uint64_t v)
{
    uint32_t off = pool_alloc(8, 8);
    harness_mem_w64(SF_POOL + off, v);
    return off;
}

static uint32_t
c80(uint16_t se, uint64_t sig)
{
    uint32_t off = pool_alloc(10, 16);
    harness_mem_w64(SF_POOL + off, sig);
    harness_mem_w16(SF_POOL + off + 8, se);
    return off;
}

/* The extended value (-1)^neg * mant * 2^e, normalized */
static uint32_t
cnum(int neg, uint64_t mant, int e)
{
    int s;

    if (!mant)
        return c80(neg ? 0x8000 : 0, 0);
    s = __builtin_clzll(mant);
    return c80((uint16_t) ((neg ? 0x8000 : 0) | (16383 + 63 - s + e)), mant << s);
}

typedef struct cval_t {
    uint32_t    off;
    const char *name;
} cval_t;

#define NV(a) ((int) (sizeof(a) / sizeof((a)[0])))

/* --------------------------------------------------------------------------
 * The program around a body
 * -------------------------------------------------------------------------- */
static void
sf_build_cw_table(void)
{
    static const uint16_t masks[3] = { 0x3f, 0x20, 0x00 };
    static const uint16_t pcs[3]   = { 3, 2, 0 };
    int                   n        = 0;

    for (int m = 0; m < 3; m++)
        for (int p = 0; p < 3; p++)
            for (int rc = 0; rc < 4; rc++)
                g_cw[n++] = (uint16_t) (0x0040 | masks[m] | (pcs[p] << 8) | (rc << 10));
    g_cw_off = pool_alloc(2 * SF_NCW, 16);
    for (int i = 0; i < SF_NCW; i++)
        harness_mem_w16(SF_POOL + g_cw_off + 2 * (uint32_t) i, g_cw[i]);
}

static void
sf_handlers(int with_pf)
{
    x86_buf_t h;

    /* Unexpected exceptions end the case with 0x80 + vector, [ESP] and
       [ESP+4] (EIP, or the error code and EIP) kept */
    for (int v = 0; v < 32; v++) {
        uint32_t at = SF_UNEXP + (uint32_t) v * 32u;
        xb_init(&h, harness_ram_ptr(at), at, 32);
        xb_u8(&h, 0x8b); xb_u8(&h, 0x04); xb_u8(&h, 0x24);                  /* MOV EAX, [ESP] */
        xb_u8(&h, 0xa3); xb_u32(&h, SF_UNEXP_ESP0);
        xb_u8(&h, 0x8b); xb_u8(&h, 0x44); xb_u8(&h, 0x24); xb_u8(&h, 0x04); /* MOV EAX, [ESP+4] */
        xb_u8(&h, 0xa3); xb_u32(&h, SF_UNEXP_ESP4);
        xb_exit(&h, (uint8_t) (0x80 | v));
        harness_install_idt_gate32(SF_IDT, v, 0x08, at, 0);
    }

    /* #MF: log EIP and the status word, FNCLEX, back to the instruction */
    xb_init(&h, harness_ram_ptr(SF_MF_HANDLER), SF_MF_HANDLER, 256);
    xb_u8(&h, 0x50);                                         /* PUSH EAX */
    xb_u8(&h, 0x51);                                         /* PUSH ECX */
    xb_u8(&h, 0xa1); xb_u32(&h, SF_MF_PTR);                  /* MOV EAX, [ptr] */
    xb_u8(&h, 0x3d); xb_u32(&h, SF_MF_END);                  /* CMP EAX, end */
    xb_u8(&h, 0x73); xb_u8(&h, 0x10);                        /* JAE skip */
    xb_u8(&h, 0x8b); xb_u8(&h, 0x4c); xb_u8(&h, 0x24); xb_u8(&h, 0x08); /* MOV ECX, [ESP+8] (EIP) */
    xb_u8(&h, 0x89); xb_u8(&h, 0x08);                        /* MOV [EAX], ECX */
    xb_u8(&h, 0xdd); xb_u8(&h, 0x78); xb_u8(&h, 0x04);       /* FNSTSW [EAX+4] */
    xb_u8(&h, 0x83); xb_u8(&h, 0x05); xb_u32(&h, SF_MF_PTR); xb_u8(&h, SF_MF_ENTRY); /* ADD [ptr], 8 */
    /* skip: */
    xb_u8(&h, 0xdb); xb_u8(&h, 0xe2);                        /* FNCLEX */
    xb_u8(&h, 0x59);                                         /* POP ECX */
    xb_u8(&h, 0x58);                                         /* POP EAX */
    xb_u8(&h, 0xcf);                                         /* IRETD */
    harness_install_idt_gate32(SF_IDT, 16, 0x08, SF_MF_HANDLER, 0);

    if (!with_pf)
        return;

    /* #PF: log FNSAVE (state unchanged: FRSTOR), CR2, error code and EIP,
       resume at [SF_RESUME] */
    xb_init(&h, harness_ram_ptr(SF_PF_HANDLER), SF_PF_HANDLER, 512);
    xb_u8(&h, 0x50);                                         /* PUSH EAX */
    xb_u8(&h, 0x51);                                         /* PUSH ECX */
    xb_u8(&h, 0xa1); xb_u32(&h, SF_PF_PTR);                  /* MOV EAX, [ptr] */
    xb_u8(&h, 0xdd); xb_u8(&h, 0x30);                        /* FNSAVE [EAX] */
    if (!cpu_dyn_accurate_fpu_env || g_scrub_ptrs) {
        for (int k = 0; k < 4; k++) {
            xb_u8(&h, 0xc7); xb_u8(&h, 0x40); xb_u8(&h, (uint8_t) (12 + 4 * k)); xb_u32(&h, 0); /* MOV DWORD [EAX+d8], 0 */
        }
    }
    xb_u8(&h, 0xdd); xb_u8(&h, 0x20);                        /* FRSTOR [EAX] */
    xb_u8(&h, 0x0f); xb_u8(&h, 0x20); xb_u8(&h, 0xd1);       /* MOV ECX, CR2 */
    xb_u8(&h, 0x89); xb_u8(&h, 0x48); xb_u8(&h, 108);        /* MOV [EAX+108], ECX */
    xb_u8(&h, 0x8b); xb_u8(&h, 0x4c); xb_u8(&h, 0x24); xb_u8(&h, 0x08); /* MOV ECX, [ESP+8] (error code) */
    xb_u8(&h, 0x89); xb_u8(&h, 0x48); xb_u8(&h, 112);        /* MOV [EAX+112], ECX */
    xb_u8(&h, 0x8b); xb_u8(&h, 0x4c); xb_u8(&h, 0x24); xb_u8(&h, 0x0c); /* MOV ECX, [ESP+12] (EIP) */
    xb_u8(&h, 0x89); xb_u8(&h, 0x48); xb_u8(&h, 116);        /* MOV [EAX+116], ECX */
    xb_u8(&h, 0x89); xb_u8(&h, 0x70); xb_u8(&h, 120);        /* MOV [EAX+120], ESI (the iteration) */
    xb_u8(&h, 0x8b); xb_u8(&h, 0x0d); xb_u32(&h, SF_RESUME); /* MOV ECX, [resume] */
    xb_u8(&h, 0x89); xb_u8(&h, 0x4c); xb_u8(&h, 0x24); xb_u8(&h, 0x0c); /* MOV [ESP+12], ECX */
    xb_u8(&h, 0x81); xb_u8(&h, 0x05); xb_u32(&h, SF_PF_PTR); xb_u32(&h, SF_PF_ENTRY); /* ADD [ptr], 128 */
    xb_u8(&h, 0x59);                                         /* POP ECX */
    xb_u8(&h, 0x58);                                         /* POP EAX */
    xb_u8(&h, 0x83); xb_u8(&h, 0xc4); xb_u8(&h, 0x04);       /* ADD ESP, 4 */
    xb_u8(&h, 0xcf);                                         /* IRETD */
    harness_install_idt_gate32(SF_IDT, 14, 0x08, SF_PF_HANDLER, 0);
}

/* The machine, the handlers and the constant pool; the case then makes its
   constants and calls sf_program */
static void
sf_begin_ne(int with_pf, int ne)
{
    /* The fault case's first pass has the page present: its blocks are
       compiled then, since a block that faults while it is being compiled
       is not kept, and the later passes run them compiled into the #PF */
    const int present = with_pf && (harness_pass == 0) && (harness_dyn_passes > 1);

    /* Known, in both FPUs: with cpu_dyn_accurate_fpu_env an instruction
       compiled into a #PF on its operand leaves the pointers of the x87
       instruction before it (codegen.c records them after the compiled
       instruction), where the interpreter has already set its own. The
       fault case keeps them out of its images unless --strict. */
    g_scrub_ptrs = with_pf && cpu_dyn_accurate_fpu_env && !harness_strict;

    harness_setup_pm32(SF_GDT, SF_CODE, SF_STACK, 1, present ? 0 : SF_FAULT_PAGE, SF_IDT);
    if (ne)
        harness_set_cr0_bits(0x20); /* NE: unmasked x87 exceptions as #MF */
    sf_handlers(with_pf);
    g_pool    = 0;
    g_nlabels = 0;
    g_nfaults      = 0;
    g_ntail_faults = 0;
    sf_build_cw_table();
}

static void
sf_begin(int with_pf)
{
    sf_begin_ne(with_pf, 1);
}

static void
sf_program(void (*body)(void), int tail_cw)
{
    uint32_t loop_top, jnz_disp, add_imm, out_end;

    xb_init(&g_b, harness_ram_ptr(SF_CODE), SF_CODE, SF_CODE_END - SF_CODE);
    g_tail_cw = tail_cw;

    e8(0xbb); e32(SF_POOL);                   /* MOV EBX, pool */
    e8(0xba); e32(SF_POOL + g_cw_off);        /* MOV EDX, control words */
    e8(0xbe); e32(SF_OUT);                    /* MOV ESI, output */
    e8(0xbf); e32(SF_FAULT_PAGE);             /* MOV EDI, not-present page */
    e8(0xb9); e32(SF_NCW);                    /* MOV ECX, iterations */
    r2(0xc7, 0x05); e32(SF_MF_PTR); e32(SF_MF_LOG);
    r2(0xc7, 0x05); e32(SF_PF_PTR); e32(SF_PF_LOG);

    loop_top = xb_here(&g_b);
    FNINIT();
    FLDCW_CUR();
    g_o    = 0;
    g_seq  = 0;
    g_tail = 0;
    body();
    g_stride = (g_o + 15) & ~15u;
    r2(0x81, 0xc6); add_imm = xb_here(&g_b); e32(0); /* ADD ESI, stride */
    harness_mem_w32(SF_CODE + add_imm, g_stride);
    e8(0x83); e8(0xc2); e8(0x02);                    /* ADD EDX, 2 */
    e8(0x49);                                        /* DEC ECX */
    r2(0x0f, 0x85); jnz_disp = xb_here(&g_b); e32(0);
    xb_patch_rel32(&g_b, jnz_disp, loop_top);

    /* The tail: one control word again, its state left in place */
    e8(0xba); e32(SF_POOL + g_cw_off + 2u * (uint32_t) tail_cw);
    e8(0xbe); e32(SF_OUT + SF_NCW * g_stride);
    FNINIT();
    FLDCW_CUR();
    g_o    = 0;
    g_seq  = 0;
    g_tail = 1;
    body();
    g_tail = 0;
    xb_exit(&g_b, 0);

    out_end = SF_OUT + (SF_NCW + 1) * g_stride;
    if (SF_CODE + xb_here(&g_b) > SF_CODE_END || out_end > SF_WIN_END) {
        fprintf(stderr, "ERROR: softfloat case too large (code 0x%x, output end 0x%08x)\n",
                xb_here(&g_b), out_end);
        exit(1);
    }
}

static void
sf_describe(uint32_t off, char *buf, size_t n)
{
    const uint32_t a = SF_WIN + off;

    if (a < SF_MF_END) {
        snprintf(buf, n, "#MF log entry %u +%u", (a - SF_MF_LOG) / SF_MF_ENTRY, (a - SF_MF_LOG) % SF_MF_ENTRY);
    } else if (a < SF_PF_END) {
        snprintf(buf, n, "#PF log entry %u +%u", (a - SF_PF_LOG) / SF_PF_ENTRY, (a - SF_PF_LOG) % SF_PF_ENTRY);
    } else if (a < SF_OUT) {
        snprintf(buf, n, "log pointers / straddling store at 0x%08x", a);
    } else if (g_stride) {
        const uint32_t it  = (a - SF_OUT) / g_stride;
        const uint32_t rel = (a - SF_OUT) % g_stride;
        const uint16_t cw  = g_cw[(it < SF_NCW) ? it : (uint32_t) g_tail_cw];
        const char    *what = "?";
        uint32_t       lo   = 0;

        for (int i = 0; i < g_nlabels && g_labels[i].o <= rel; i++) {
            what = g_labels[i].what;
            lo   = g_labels[i].o;
        }
        snprintf(buf, n, "%s cw=%04x (RC%d PC%d mask %02x) +0x%x: %s +%u",
                 (it < SF_NCW) ? "iter" : "tail", cw, (cw >> 10) & 3, (cw >> 8) & 3, cw & 0x3f,
                 rel, what, rel - lo);
    } else
        snprintf(buf, n, "?");
}

/* --------------------------------------------------------------------------
 * Shared value sets
 * -------------------------------------------------------------------------- */
static cval_t g_f32[16], g_f64[20], g_x80[40];
static int    g_nf32, g_nf64, g_nx80;

#define ADD(set, cnt, expr, nm) ((set)[(cnt)].off = (expr), (set)[(cnt)].name = (nm), (cnt)++)

static void
values_ldst(void)
{
    g_nf32 = g_nf64 = g_nx80 = 0;
    ADD(g_f32, g_nf32, c32(0x00000000u), "+0");
    ADD(g_f32, g_nf32, c32(0x80000000u), "-0");
    ADD(g_f32, g_nf32, c32(0x00000001u), "min denormal");
    ADD(g_f32, g_nf32, c32(0x807fffffu), "-max denormal");
    ADD(g_f32, g_nf32, c32(0x00800000u), "min normal");
    ADD(g_f32, g_nf32, c32(0x7f7fffffu), "max");
    ADD(g_f32, g_nf32, c32(0x7f800000u), "+inf");
    ADD(g_f32, g_nf32, c32(0xff800000u), "-inf");
    ADD(g_f32, g_nf32, c32(0x7fc00000u), "QNaN");
    ADD(g_f32, g_nf32, c32(0x7f800001u), "SNaN");
    ADD(g_f32, g_nf32, c32(0xffc12345u), "-QNaN payload");
    ADD(g_f32, g_nf32, c32(0x3eaaaaabu), "1/3");

    ADD(g_f64, g_nf64, c64(0x0000000000000000ull), "+0");
    ADD(g_f64, g_nf64, c64(0x8000000000000000ull), "-0");
    ADD(g_f64, g_nf64, c64(0x0000000000000001ull), "min denormal");
    ADD(g_f64, g_nf64, c64(0x800fffffffffffffull), "-max denormal");
    ADD(g_f64, g_nf64, c64(0x0010000000000000ull), "min normal");
    ADD(g_f64, g_nf64, c64(0x7fefffffffffffffull), "max");
    ADD(g_f64, g_nf64, c64(0x7ff0000000000000ull), "+inf");
    ADD(g_f64, g_nf64, c64(0xfff0000000000000ull), "-inf");
    ADD(g_f64, g_nf64, c64(0x7ff8000000000000ull), "QNaN");
    ADD(g_f64, g_nf64, c64(0x7ff0000000000001ull), "SNaN");
    ADD(g_f64, g_nf64, c64(0xfff8123456789abcull), "-QNaN payload");
    ADD(g_f64, g_nf64, c64(0x3fd5555555555555ull), "1/3");
    ADD(g_f64, g_nf64, c64(0x36a0000000000000ull), "2^-149 (f32 min denormal)");
    ADD(g_f64, g_nf64, c64(0x47f0000000000000ull), "2^128 (f32 overflow)");
    ADD(g_f64, g_nf64, c64(0x3ff0000010000000ull), "1+2^-24 (f32 tie)");
    ADD(g_f64, g_nf64, c64(0x3ff0000030000000ull), "1+3*2^-24 (f32 tie up)");
    ADD(g_f64, g_nf64, c64(0x36a8000000000000ull), "1.5*2^-149 (f32 denormal tie)");
}

static void
values_x80(void)
{
    g_nx80 = 0;
    ADD(g_x80, g_nx80, cnum(0, 0, 0), "+0");
    ADD(g_x80, g_nx80, cnum(1, 0, 0), "-0");
    ADD(g_x80, g_nx80, cnum(0, 1, 0), "1.0");
    ADD(g_x80, g_nx80, cnum(1, 3, -1), "-1.5");
    ADD(g_x80, g_nx80, c80(0x4000, 0xc90fdaa22168c235ull), "pi");
    ADD(g_x80, g_nx80, c80(0x3ffd, 0xaaaaaaaaaaaaaaabull), "1/3");
    ADD(g_x80, g_nx80, cnum(0, (1ull << 24) + 1, -24), "1+2^-24 (f32 tie)");
    ADD(g_x80, g_nx80, cnum(1, (1ull << 24) + 3, -24), "-(1+3*2^-24) (f32 tie up)");
    ADD(g_x80, g_nx80, cnum(0, (1ull << 63) + (1ull << 39) + 1, -63), "1+2^-24+2^-63 (f32 above tie)");
    ADD(g_x80, g_nx80, cnum(0, (1ull << 53) + 1, -53), "1+2^-53 (f64 tie)");
    ADD(g_x80, g_nx80, cnum(1, (1ull << 53) + 3, -53), "-(1+3*2^-53) (f64 tie up)");
    ADD(g_x80, g_nx80, cnum(0, 1, 128), "2^128 (f32 overflow)");
    ADD(g_x80, g_nx80, cnum(1, (1ull << 25) - 1, 103), "-(2^128-2^103) (f32 max+half ulp)");
    ADD(g_x80, g_nx80, cnum(0, 1, 1024), "2^1024 (f64 overflow)");
    ADD(g_x80, g_nx80, cnum(0, 1, -127), "2^-127 (f32 denormal)");
    ADD(g_x80, g_nx80, cnum(0, 3, -150), "1.5*2^-149 (f32 denormal tie)");
    ADD(g_x80, g_nx80, cnum(1, 1, -150), "-2^-150 (f32 underflow tie)");
    ADD(g_x80, g_nx80, cnum(0, 1, -160), "2^-160 (f32 underflow)");
    ADD(g_x80, g_nx80, cnum(0, 3, -1075), "1.5*2^-1074 (f64 denormal tie)");
    ADD(g_x80, g_nx80, cnum(0, 1, -1080), "2^-1080 (f64 underflow)");
    ADD(g_x80, g_nx80, c80(0x0000, 0x0000000000000001ull), "x80 min denormal");
    ADD(g_x80, g_nx80, c80(0x8000, 0x8000000000000001ull), "-x80 pseudo-denormal");
    ADD(g_x80, g_nx80, c80(0x0001, 0x8000000000000000ull), "x80 min normal");
    ADD(g_x80, g_nx80, c80(0x7ffe, 0xffffffffffffffffull), "x80 max");
    ADD(g_x80, g_nx80, c80(0x7fff, 0x8000000000000000ull), "+inf");
    ADD(g_x80, g_nx80, c80(0xffff, 0x8000000000000000ull), "-inf");
    ADD(g_x80, g_nx80, c80(0x7fff, 0xc000000000000000ull), "QNaN");
    ADD(g_x80, g_nx80, c80(0x7fff, 0x8000000000000001ull), "SNaN");
    ADD(g_x80, g_nx80, c80(0xffff, 0xc123456789abcdefull), "-QNaN payload");
    ADD(g_x80, g_nx80, c80(0x4000, 0x4000000000000000ull), "unnormal");
    ADD(g_x80, g_nx80, c80(0x7fff, 0x0000000000000000ull), "pseudo-inf");
    ADD(g_x80, g_nx80, c80(0x7fff, 0x4000000000000001ull), "pseudo-NaN");
}

/* --------------------------------------------------------------------------
 * pm32_x87_sf_ldst: FLD/FST/FSTP m32/m64/m80 of specials, rounding on store,
 * overflow and underflow
 * -------------------------------------------------------------------------- */
static void
body_ldst(void)
{
    for (int i = 0; i < g_nf32; i++) {
        label("FLD m32 %s", g_f32[i].name);
        FLD32(g_f32[i].off); SW();
        FST32(); SW();
        FST64(); SW();
        FSTP80(); SW();
        ffree_all();
        seq_end(8);
    }
    for (int i = 0; i < g_nf64; i++) {
        label("FLD m64 %s", g_f64[i].name);
        FLD64(g_f64[i].off); SW();
        FST32(); SW();
        FST64(); SW();
        FSTP80(); SW();
        ffree_all();
        seq_end(8);
    }
    for (int i = 0; i < g_nx80; i++) {
        label("FLD m80 %s", g_x80[i].name);
        FLD80(g_x80[i].off); SW();
        FST32(); SW();
        FST64(); SW();
        FSTP80(); SW();
        FLD80(g_x80[i].off);
        FSTP32(); SW();
        FLD80(g_x80[i].off);
        FSTP64(); SW();
        ffree_all();
        seq_end(8);
    }
    /* With an operand-size prefix, which selects the other half of the
       recompiler's tables (the instructions do the same) */
    label("66h: FLD, FST(P), FILD, FIST(P), arithmetic");
    e8(0x66); FLD64(g_f64[11].off); SW();
    e8(0x66); FLD32(g_f32[11].off); SW();
    e8(0x66); FST64(); SW();
    e8(0x66); FST32(); SW();
    e8(0x66); FSTP64(); SW();
    e8(0x66); FILD32(g_f32[1].off); SW();
    e8(0x66); FISTP64(); SW();
    e8(0x66); i_op(0xd8, 0, g_f32[11].off); SW(); /* FADD m32 */
    e8(0x66); i_op(0xdc, 4, g_f64[11].off); SW(); /* FSUB m64 */
    e8(0x66); FSTP32(); SW();
    label("66h: register moves");
    FLD64(g_f64[11].off);
    e8(0x66); r2(0xd9, 0xc0); SW(); /* FLD ST(0) */
    e8(0x66); r2(0xd9, 0xe8); SW(); /* FLD1 */
    e8(0x66); r2(0xd9, 0xc9); SW(); /* FXCH ST(1) */
    e8(0x66); r2(0xdd, 0xd2); SW(); /* FST ST(2) */
    e8(0x66); r2(0xd9, 0xe0); SW(); /* FCHS */
    e8(0x66); r2(0xd9, 0xfa); SW(); /* FSQRT */
    e8(0x66); r2(0xdd, 0xd9); SW(); /* FSTP ST(1) */
    dump();
    ffree_all();
    body_end();
}

static void
setup_pm32_x87_sf_ldst(void)
{
    sf_begin(0);
    values_ldst();
    values_x80();
    sf_program(body_ldst, 12 + 1);
}

/* --------------------------------------------------------------------------
 * pm32_x87_sf_int: FILD/FIST/FISTP m16/m32/m64 at the boundaries, every RC,
 * the integer indefinite
 * -------------------------------------------------------------------------- */
static cval_t g_i16[8], g_i32[8], g_i64[8], g_fi[40];
static int    g_ni16, g_ni32, g_ni64, g_nfi;

static void
body_int(void)
{
    for (int i = 0; i < g_ni16; i++) {
        label("FILD m16 %s", g_i16[i].name);
        FILD16(g_i16[i].off); SW();
        FST32(); SW();
        FSTP80(); SW();
        seq_end(16);
    }
    for (int i = 0; i < g_ni32; i++) {
        label("FILD m32 %s", g_i32[i].name);
        FILD32(g_i32[i].off); SW();
        FST32(); SW();
        FSTP80(); SW();
        seq_end(16);
    }
    for (int i = 0; i < g_ni64; i++) {
        label("FILD m64 %s", g_i64[i].name);
        FILD64(g_i64[i].off); SW();
        FST32(); SW();
        FST64(); SW();
        FSTP80(); SW();
        seq_end(16);
    }
    for (int i = 0; i < g_nfi; i++) {
        label("FIST %s", g_fi[i].name);
        FLD80(g_fi[i].off);
        FIST16(); SW();
        FIST32(); SW();
        FISTP64(); SW();
        FLD80(g_fi[i].off);
        FISTP16(); SW();
        FLD80(g_fi[i].off);
        FISTP32(); SW();
        ffree_all();
        seq_end(8);
    }
    body_end();
}

static void
setup_pm32_x87_sf_int(void)
{
    sf_begin(0);
    g_ni16 = g_ni32 = g_ni64 = g_nfi = 0;
    ADD(g_i16, g_ni16, c16(0x0000), "0");
    ADD(g_i16, g_ni16, c16(0xffff), "-1");
    ADD(g_i16, g_ni16, c16(0x7fff), "2^15-1");
    ADD(g_i16, g_ni16, c16(0x8000), "-2^15");
    ADD(g_i32, g_ni32, c32(0x7fffffffu), "2^31-1");
    ADD(g_i32, g_ni32, c32(0x80000000u), "-2^31");
    ADD(g_i32, g_ni32, c32(0x01000001u), "2^24+1");
    ADD(g_i32, g_ni32, c32(0xfeffffffu), "-(2^24+1)");
    ADD(g_i64, g_ni64, c64(0x7fffffffffffffffull), "2^63-1");
    ADD(g_i64, g_ni64, c64(0x8000000000000000ull), "-2^63");
    ADD(g_i64, g_ni64, c64(0x0020000000000001ull), "2^53+1");
    ADD(g_i64, g_ni64, c64(0xffffffffffffffffull), "-1");
    ADD(g_i64, g_ni64, c64(0x0000000000000000ull), "0");

    ADD(g_fi, g_nfi, cnum(0, 1, -1), "0.5");
    ADD(g_fi, g_nfi, cnum(0, 3, -1), "1.5");
    ADD(g_fi, g_nfi, cnum(0, 5, -1), "2.5");
    ADD(g_fi, g_nfi, cnum(1, 1, -1), "-0.5");
    ADD(g_fi, g_nfi, cnum(1, 5, -1), "-2.5");
    ADD(g_fi, g_nfi, cnum(1, 0, 0), "-0");
    ADD(g_fi, g_nfi, cnum(0, 1, -200), "2^-200");
    ADD(g_fi, g_nfi, cnum(1, 1, -200), "-2^-200");
    ADD(g_fi, g_nfi, cnum(0, 65534 + 1, -1), "32767.5");
    ADD(g_fi, g_nfi, cnum(0, 32767 * 4 + 1, -2), "32767.25");
    ADD(g_fi, g_nfi, cnum(0, 32768, 0), "32768");
    ADD(g_fi, g_nfi, cnum(1, 32768 * 2 + 1, -1), "-32768.5");
    ADD(g_fi, g_nfi, cnum(1, 32768 * 4 + 1, -2), "-32768.25");
    ADD(g_fi, g_nfi, cnum(1, 32769, 0), "-32769");
    ADD(g_fi, g_nfi, cnum(0, 0xffffffffull, -1), "2^31-0.5");
    ADD(g_fi, g_nfi, cnum(0, 1, 31), "2^31");
    ADD(g_fi, g_nfi, cnum(1, 0x100000001ull, -1), "-2^31-0.5");
    ADD(g_fi, g_nfi, cnum(1, 0x80000001ull, 0), "-2^31-1");
    ADD(g_fi, g_nfi, cnum(0, 0xffffffffffffffffull, 0), "2^64-1");
    ADD(g_fi, g_nfi, cnum(0, 1, 63), "2^63");
    ADD(g_fi, g_nfi, cnum(1, 1, 63), "-2^63");
    ADD(g_fi, g_nfi, cnum(1, 0x8000000000000001ull, 0), "-2^63-1");
    ADD(g_fi, g_nfi, cnum(0, 0x7fffffffffffffffull, 0), "2^63-1");
    ADD(g_fi, g_nfi, cnum(0, 0xffffffffffffffffull, -1), "2^63-0.5");
    ADD(g_fi, g_nfi, c80(0x7fff, 0xc000000000000000ull), "QNaN");
    ADD(g_fi, g_nfi, c80(0x7fff, 0x8000000000000001ull), "SNaN");
    ADD(g_fi, g_nfi, c80(0x7fff, 0x8000000000000000ull), "+inf");
    ADD(g_fi, g_nfi, c80(0xffff, 0x8000000000000000ull), "-inf");
    ADD(g_fi, g_nfi, c80(0x0000, 0x0000000000000001ull), "x80 denormal");
    ADD(g_fi, g_nfi, c80(0x4000, 0x4000000000000000ull), "unnormal");
    sf_program(body_int, 12 + 2);
}

/* --------------------------------------------------------------------------
 * pm32_x87_sf_stack: empty registers (stack underflow), stack overflow,
 * FLD ST(i), FST/FSTP ST(i), FXCH, FLDZ/FLD1/FCHS/FABS, FFREE, FINCSTP
 * -------------------------------------------------------------------------- */
static uint32_t g_k_tie, g_k_tie53, g_k_a, g_k_b, g_k_c, g_k_d, g_k_zero, g_k_big;
static uint32_t g_k_f64, g_k_f32, g_k_i16;

/* C1 set (FXAM of a negative ST(0)) before an instruction that clears it */
#define C1_SET() r2(0xd9, 0xe5)

static void
body_stack(void)
{
    label("FLD ST(3) empty");
    r2(0xd9, 0xc3); SW();
    FSTP80(); SW();
    label("FST/FSTP ST(i) empty");
    r2(0xdd, 0xd2); SW();          /* FST ST(2) */
    r2(0xdd, 0xd9); SW();          /* FSTP ST(1) */
    label("FXCH both empty");
    r2(0xd9, 0xc9); SW();          /* FXCH ST(1) */
    r2(0xd9, 0xcd); SW();          /* FXCH ST(5) */
    label("FXCH ST(i) empty");
    r2(0xd9, 0xe8);                /* FLD1 */
    r2(0xd9, 0xcc); SW();          /* FXCH ST(4) */
    r2(0xd9, 0xcc); SW();          /* FXCH ST(4) back */
    label("FCHS/FABS empty");
    ffree_all();
    r2(0xd9, 0xe0); SW();          /* FCHS */
    r2(0xd9, 0xe1); SW();          /* FABS */
    label("FLDZ FCHS, FLD1 FABS FCHS");
    r2(0xd9, 0xee); r2(0xd9, 0xe0); SW(); FSTP80();
    r2(0xd9, 0xe8); r2(0xd9, 0xe1); r2(0xd9, 0xe0); SW(); FSTP80(); SW();
    ffree_all();
    save_reset();

    label("stack overflow");
    for (int i = 0; i < 8; i++)
        r2(0xd9, 0xe8);            /* FLD1 x8 */
    SW();
    r2(0xd9, 0xe8); SW();          /* FLD1: overflow */
    r2(0xd9, 0xee); SW();          /* FLDZ: overflow */
    FLD80(g_k_a); SW();            /* FLD m80: overflow */
    r2(0xd9, 0xcf); SW();          /* FXCH ST(7) */
    r2(0xd9, 0xe0);                /* FCHS */
    r2(0xd9, 0xcb);                /* FXCH ST(3) */
    r2(0xd9, 0xe1); SW();          /* FABS */
    save_reset();

    label("FXCH chain with arithmetic");
    FLD80(g_k_a); FLD80(g_k_b); FLD80(g_k_c); FLD80(g_k_d);
    r2(0xd9, 0xc9);                /* FXCH ST(1) */
    r2(0xd9, 0xcb);                /* FXCH ST(3) */
    r2(0xd9, 0xca);                /* FXCH ST(2) */
    r2(0xd8, 0xc2);                /* FADD ST, ST(2) */
    r2(0xd9, 0xc9);                /* FXCH ST(1) */
    r2(0xdc, 0xe3);                /* FSUBR ST(3), ST */
    r2(0xd9, 0xc8);                /* FXCH ST(0) */
    r2(0xd9, 0xcb);                /* FXCH ST(3) */
    r2(0xde, 0xf9);                /* FDIVP ST(1), ST */
    r2(0xd9, 0xca);                /* FXCH ST(2) */
    SW();
    FSTP80(); FSTP80(); FSTP80(); SW();
    r2(0xd9, 0xc9); SW();          /* FXCH ST(1): ST(1) empty */
    ffree_all();
    seq_end(1);

    label("FXCH clears C1");
    FLD80(g_k_a);
    FLD80(g_k_tie);
    FST32(); SW();                 /* rounds up: C1 */
    r2(0xd9, 0xc9); SW();          /* FXCH ST(1) */
    r2(0xd9, 0xc9);                /* FXCH ST(1) */
    FLD80(g_k_tie53);
    FST64(); SW();
    r2(0xd9, 0xca); SW();          /* FXCH ST(2) */
    label("FXCH after an exception");
    FLD80(g_k_zero);
    r2(0xd8, 0xf9);                /* FDIVR ST, ST(1): x / 0 */
    SW();
    r2(0xd9, 0xc9); SW();          /* FXCH ST(1): #MF first when ZE is unmasked */
    FLD80(g_k_big);
    r2(0xd8, 0xc8);                /* FMUL ST, ST(0): overflow */
    SW();
    r2(0xd9, 0xcb); SW();          /* FXCH ST(3) */
    dump();
    ffree_all();
    seq_end(1);

    /* Each of these clears C1 when it raises nothing: FXAM of -28 sets
       it first */
    label("C1 set, FLD ST(1)");
    FLD80(g_k_a); FLD80(g_k_c); C1_SET();
    r2(0xd9, 0xc1); SW();          /* FLD ST(1) */
    ffree_all();
    label("C1 set, FST ST(1)");
    FLD80(g_k_a); FLD80(g_k_c); C1_SET();
    r2(0xdd, 0xd1); SW();          /* FST ST(1) */
    C1_SET();
    r2(0xdd, 0xd9); SW();          /* FSTP ST(1) */
    FSTP80(); SW();
    label("C1 set, FLDZ, FLD1");
    FLD80(g_k_c); C1_SET();
    r2(0xd9, 0xee); SW();          /* FLDZ */
    FLD80(g_k_c); C1_SET();
    r2(0xd9, 0xe8); SW();          /* FLD1 */
    ffree_all();
    label("C1 set, FCHS, FABS");
    FLD80(g_k_c); C1_SET();
    r2(0xd9, 0xe0); SW();          /* FCHS */
    FLD80(g_k_c); C1_SET();
    r2(0xd9, 0xe1); SW();          /* FABS */
    FSTP80(); FSTP80();
    label("C1 set, FLD m32/m64, FILD m16");
    FLD80(g_k_c); C1_SET();
    FLD64(g_k_f64); SW();
    FLD80(g_k_c); C1_SET();
    FLD32(g_k_f32); SW();
    FLD80(g_k_c); C1_SET();
    FILD16(g_k_i16); SW();
    ffree_all();
    label("C1 set, FST(P) m64, FISTP m64");
    FLD80(g_k_c); C1_SET();
    FST64(); SW();                 /* -28: exact */
    C1_SET();
    FSTP64(); SW();
    FLD80(g_k_c); C1_SET();
    FISTP64(); SW();
    seq_end(1);

    /* The loads onto a full stack: overflow (IE, C1 set), ST(-1) not
       written */
    label("FLD m64/m32, FILD onto a full stack");
    for (int i = 0; i < 7; i++)
        r2(0xd9, 0xe8);            /* FLD1 x7 */
    FLD80(g_k_c);
    SW();
    FLD64(g_k_f64); SW();          /* a normal double: overflow */
    FLD32(g_k_f32); SW();
    FILD16(g_k_i16); SW();
    dump();
    r2(0xdd, 0xc0);                /* FFREE ST(0) */
    r2(0xd9, 0xf7);                /* FINCSTP: ST(-1) is the freed register */
    FLD64(g_k_f64); SW();          /* fits */
    FLD64(g_k_f64); SW();          /* overflow again */
    save_reset();

    label("FFREE, FINCSTP, FDECSTP");
    r2(0xd9, 0xee); r2(0xd9, 0xe8);
    r2(0xdd, 0xc1);                /* FFREE ST(1) */
    r2(0xd9, 0xc9); SW();          /* FXCH ST(1) */
    r2(0xd9, 0xf7); SW();          /* FINCSTP */
    r2(0xd9, 0xf6); SW();          /* FDECSTP */
    r2(0xd9, 0xf6);                /* FDECSTP */
    r2(0xd9, 0xc9); SW();          /* FXCH ST(1) */
    FLD80(g_k_c);
    r2(0xdd, 0xd3); SW();          /* FST ST(3) */
    r2(0xdd, 0xdb); SW();          /* FSTP ST(3) */
    r2(0xd9, 0xc3); SW();          /* FLD ST(3) */
    r2(0xd9, 0xc0); SW();          /* FLD ST(0) */
    ffree_all();
    seq_end(1);

    /* FXCH is the last x87 instruction before the environment is stored:
       with --fpu-env its FIP, FCS and FOP must be there, the data pointer
       still the FLD's */
    label("FXCH, then FNSTENV");
    FLD80(g_k_a); FLD80(g_k_b);
    r2(0xd9, 0xc9);                /* FXCH ST(1) */
    fnstenv_o();
    body_end();
}

static void
setup_pm32_x87_sf_stack(void)
{
    sf_begin(0);
    g_k_a     = cnum(0, 3, -1);
    g_k_b     = c80(0x3ffd, 0xaaaaaaaaaaaaaaabull);
    g_k_c     = cnum(1, 7, 2);
    g_k_d     = c80(0x0000, 0x0000000000000003ull);
    g_k_tie   = cnum(0, (1ull << 63) + (1ull << 39) + 1, -63);
    g_k_tie53 = cnum(0, (1ull << 63) + (1ull << 10) + 1, -63);
    g_k_zero  = cnum(0, 0, 0);
    g_k_big   = c80(0x7ff0, 0xc000000000000000ull);
    g_k_f64   = c64(0x4008000000000000ull); /* 3.0 */
    g_k_f32   = c32(0x3eaaaaabu);
    g_k_i16   = c16(0xfff9);
    sf_program(body_stack, 12 + 3);
}

/* --------------------------------------------------------------------------
 * pm32_x87_sf_add / pm32_x87_sf_muldiv: the arithmetic in every form,
 * normal, denormal, NaN and infinite operands, tie rounding patterns
 * -------------------------------------------------------------------------- */
static cval_t g_a80[20], g_b32[16], g_b64[16], g_bi16[8], g_bi32[8];
static int    g_na80, g_nb32, g_nb64, g_nbi16, g_nbi32;
static cval_t      g_sq[8];
static uint32_t    g_k_zero32;
static int         g_nsq;
static const int  *g_ops;
static int         g_nops;
static int         g_with_sqrt;

static const char *const arith_name[8] = { "FADD", "FMUL", "FCOM", "FCOMP", "FSUB", "FSUBR", "FDIV", "FDIVR" };

static void
values_arith(void)
{
    g_na80 = g_nb32 = g_nb64 = g_nbi16 = g_nbi32 = 0;
    ADD(g_a80, g_na80, cnum(0, 1, 0), "1.0");
    ADD(g_a80, g_na80, c80(0x3ffd, 0xaaaaaaaaaaaaaaabull), "1/3");
    ADD(g_a80, g_na80, cnum(1, 5, -1), "-2.5");
    ADD(g_a80, g_na80, cnum(0, 0, 0), "+0");
    ADD(g_a80, g_na80, cnum(1, 0, 0), "-0");
    ADD(g_a80, g_na80, c80(0x7fff, 0x8000000000000000ull), "+inf");
    ADD(g_a80, g_na80, c80(0xffff, 0x8000000000000000ull), "-inf");
    ADD(g_a80, g_na80, c80(0x7fff, 0xc000000000000000ull), "QNaN");
    ADD(g_a80, g_na80, c80(0xffff, 0x8000000000000005ull), "-SNaN");
    ADD(g_a80, g_na80, c80(0x0000, 0x0000000000000001ull), "x80 denormal");
    ADD(g_a80, g_na80, cnum(0, (1ull << 23) + 1, -23), "1+2^-23");
    ADD(g_a80, g_na80, cnum(0, (1ull << 52) + 1, -52), "1+2^-52");
    ADD(g_a80, g_na80, cnum(1, (1ull << 63) + 1, -63), "-(1+2^-63)");
    ADD(g_a80, g_na80, c80(0x7ffe, 0xffffffffffffffffull), "x80 max");
    ADD(g_a80, g_na80, c80(0x0001, 0x8000000000000000ull), "x80 min normal");

    ADD(g_b32, g_nb32, c32(0x40400000u), "3.0");
    ADD(g_b32, g_nb32, c32(0x3eaaaaabu), "1/3");
    ADD(g_b32, g_nb32, c32(0x00000001u), "denormal");
    ADD(g_b32, g_nb32, c32(0x80000000u), "-0");
    ADD(g_b32, g_nb32, c32(0x00000000u), "+0");
    ADD(g_b32, g_nb32, c32(0x7f800000u), "+inf");
    ADD(g_b32, g_nb32, c32(0xffc00000u), "-QNaN");
    ADD(g_b32, g_nb32, c32(0x7f800001u), "SNaN");
    ADD(g_b32, g_nb32, c32(0x7f7fffffu), "max");
    ADD(g_b32, g_nb32, c32(0x33800000u), "2^-24");

    ADD(g_b64, g_nb64, c64(0x4008000000000000ull), "3.0");
    ADD(g_b64, g_nb64, c64(0x3fb999999999999aull), "0.1");
    ADD(g_b64, g_nb64, c64(0x0000000000000001ull), "denormal");
    ADD(g_b64, g_nb64, c64(0x8000000000000000ull), "-0");
    ADD(g_b64, g_nb64, c64(0x7ff0000000000000ull), "+inf");
    ADD(g_b64, g_nb64, c64(0xfff0000000000000ull), "-inf");
    ADD(g_b64, g_nb64, c64(0x7ff8000000000000ull), "QNaN");
    ADD(g_b64, g_nb64, c64(0xfff0000000000001ull), "-SNaN");
    ADD(g_b64, g_nb64, c64(0x3ca0000000000000ull), "2^-53");
    ADD(g_b64, g_nb64, c64(0x3bf0000000000000ull), "2^-64");
    ADD(g_b64, g_nb64, c64(0x7fefffffffffffffull), "max");
    ADD(g_b64, g_nb64, c64(0x0010000000000000ull), "min normal");

    ADD(g_bi16, g_nbi16, c16(0x0000), "0");
    ADD(g_bi16, g_nbi16, c16(0x0003), "3");
    ADD(g_bi16, g_nbi16, c16(0xfff9), "-7");
    ADD(g_bi16, g_nbi16, c16(0x7fff), "2^15-1");
    ADD(g_bi16, g_nbi16, c16(0x8000), "-2^15");

    ADD(g_bi32, g_nbi32, c32(0x00000000u), "0");
    ADD(g_bi32, g_nbi32, c32(0x0000000au), "10");
    ADD(g_bi32, g_nbi32, c32(0x7fffffffu), "2^31-1");
    ADD(g_bi32, g_nbi32, c32(0x80000000u), "-2^31");
    ADD(g_bi32, g_nbi32, c32(0x01000001u), "2^24+1");
    g_k_zero32 = c32(0);
}

static void
body_arith(void)
{
    static const uint8_t mem_opc[4] = { 0xd8, 0xdc, 0xda, 0xde };
    static const char   *mem_name[4] = { "m32", "m64", "m32int", "m16int" };

    for (int k = 0; k < g_nops; k++) {
        const int r = g_ops[k];

        for (int f = 0; f < 4; f++) {
            const cval_t *bs = (f == 0) ? g_b32 : (f == 1) ? g_b64 : (f == 2) ? g_bi32 : g_bi16;
            const int     nb = (f == 0) ? g_nb32 : (f == 1) ? g_nb64 : (f == 2) ? g_nbi32 : g_nbi16;

            for (int j = 0; j < nb; j++)
                for (int i = 0; i < g_na80; i++) {
                    /* Known in the double-based FPU: a compiled FDIV/FDIVR
                       m32 with an extended denormal in ST(0)
                       (x87_dyn_fdiv_denormal) gets the single from the
                       double the block loaded, an SNaN already quieted, and
                       raises no IE; the interpreter does. Left out of the
                       default mode unless --strict. */
                    if (!harness_softfloat && !harness_strict && f == 0 && (r == 6 || r == 7) &&
                        !strcmp(g_a80[i].name, "x80 denormal") && !strcmp(bs[j].name, "SNaN"))
                        continue;
                    label("%s %s: %s, %s", arith_name[r], mem_name[f], g_a80[i].name, bs[j].name);
                    FLD80(g_a80[i].off);
                    i_op(mem_opc[f], r, bs[j].off);
                    SW();
                    FSTP80();
                    seq_end(24);
                }
        }
        /* ST(0),ST(1) (D8), ST(1),ST(0) (DC) and the popping form (DE) */
        for (int f = 0; f < 3; f++) {
            static const uint8_t reg_opc[3]  = { 0xd8, 0xdc, 0xde };
            static const char   *reg_name[3] = { "ST,ST(1)", "ST(1),ST", "P ST(1),ST" };

            for (int j = 0; j < g_na80; j++)
                for (int i = 0; i < g_na80; i++) {
                    label("%s %s: %s, %s", arith_name[r], reg_name[f], g_a80[i].name, g_a80[j].name);
                    FLD80(g_a80[j].off);
                    FLD80(g_a80[i].off);
                    r2(reg_opc[f], (uint8_t) (0xc0 | (r << 3) | 1));
                    SW();
                    FSTP80();
                    if (f != 2)
                        FSTP80();
                    else
                        ffree_all();
                    seq_end(24);
                }
        }
    }
    /* Each form straight after an instruction that raised ZE: with ZE
       unmasked the exception is pending (ES) when it starts, and it must be
       taken as #MF there, before it runs (the compiled form hands over to
       the handler, sf_guard_pending) */
    for (int k = 0; k < g_nops; k++) {
        static const uint8_t mem_opc[4]  = { 0xd8, 0xdc, 0xda, 0xde };
        static const uint8_t reg_opc[3]  = { 0xd8, 0xdc, 0xde };
        static const char   *form_name[7] = { "m32", "m64", "m32int", "m16int", "ST,ST(1)", "ST(1),ST", "P ST(1),ST" };
        const int            r            = g_ops[k];

        for (int f = 0; f < 7; f++) {
            label("%s %s after an exception", arith_name[r], form_name[f]);
            FLD80(g_a80[2].off);              /* -2.5 */
            FLD80(g_a80[0].off);              /* 1.0 */
            i_op(0xd8, 6, g_k_zero32);        /* FDIV m32 0: ZE */
            SW();
            if (f < 4) {
                const uint32_t b = (f == 0) ? g_b32[0].off : (f == 1) ? g_b64[0].off : (f == 2) ? g_bi32[1].off : g_bi16[1].off;
                i_op(mem_opc[f], r, b);
            } else
                r2(reg_opc[f - 4], (uint8_t) (0xc0 | (r << 3) | 1));
            SW();
            FSTP80();
            FSTP80();
            ffree_all();
            seq_end(24);
        }
    }
    if (g_with_sqrt) {
        label("FSQRT after an exception");
        FLD80(g_a80[0].off);
        i_op(0xd8, 6, g_k_zero32);
        r2(0xd9, 0xfa);
        SW();
        FSTP80();
        ffree_all();
        seq_end(24);
        for (int i = 0; i < g_na80 + g_nsq; i++) {
            const cval_t *v = (i < g_na80) ? &g_a80[i] : &g_sq[i - g_na80];

            label("FSQRT %s", v->name);
            FLD80(v->off);
            r2(0xd9, 0xfa);
            SW();
            FSTP80();
            seq_end(24);
        }
    }
    body_end();
}

static void
setup_pm32_x87_sf_add(void)
{
    static const int ops[] = { 0, 4, 5 }; /* FADD, FSUB, FSUBR */

    sf_begin(0);
    values_arith();
    g_ops       = ops;
    g_nops      = NV(ops);
    g_with_sqrt = 0;
    g_nsq       = 0;
    sf_program(body_arith, 12 + 4);
}

static void
setup_pm32_x87_sf_muldiv(void)
{
    static const int ops[] = { 1, 6, 7 }; /* FMUL, FDIV, FDIVR */

    sf_begin(0);
    values_arith();
    g_ops       = ops;
    g_nops      = NV(ops);
    g_with_sqrt = 1;
    g_nsq       = 0;
    ADD(g_sq, g_nsq, cnum(0, 2, 0), "2");
    ADD(g_sq, g_nsq, cnum(0, 4, 0), "4");
    ADD(g_sq, g_nsq, cnum(0, 3, 0), "3");
    ADD(g_sq, g_nsq, cnum(1, 1, 0), "-1");
    ADD(g_sq, g_nsq, cnum(0, 3, -1076), "1.5*2^-1075");
    ADD(g_sq, g_nsq, cnum(0, 0xffffffffffffffffull, 0), "2^64-1");
    sf_program(body_arith, 24 + 5);
}

/* --------------------------------------------------------------------------
 * pm32_x87_sf_cmp: FCOM, FCOMP, FCOMPP, FUCOM(P)(P), FICOM(P), FTST, FXAM, then FNSTSW AX
 * with SAHF and TEST patterns
 * -------------------------------------------------------------------------- */
static cval_t g_ca[16], g_cb32[8], g_cb64[8], g_cbi16[4], g_cbi32[4];
static int    g_nca, g_ncb32, g_ncb64, g_ncbi16, g_ncbi32;

/* Random operands of every class, half of them near each other, in every
   compare; empty registers too */
static uint64_t g_rs;
static uint32_t *g_rnd;
static int       g_nrnd;

static uint64_t
rnd(void)
{
    g_rs ^= g_rs << 13; g_rs ^= g_rs >> 7; g_rs ^= g_rs << 17;
    return g_rs * 0x9E3779B97F4A7C15ull >> 7;
}

static uint64_t
rnd_sig(void)
{
    uint64_t v = rnd() ^ (rnd() << 32);
    switch (rnd() % 4) {
        case 0: return v;
        case 1: return v & (~0ull << (rnd() % 63));
        case 2: return ~0ull << (rnd() % 64);
        default: return 1ull << (rnd() % 64);
    }
}

static uint32_t
rnd_f32(void)
{
    uint32_t s = (uint32_t) (rnd() & 1) << 31, f = (uint32_t) (rnd_sig() >> 41);
    switch (rnd() % 12) {
        case 0: case 1: return s;
        case 2: return s | f;
        case 3: return s | 0x7f800000u;
        case 4: return s | 0x7fc00000u | f;
        case 5: return s | 0x7f800000u | (f & 0x3fffffu);
        case 6: return s | 0x00800000u;
        case 7: return s | 0x7f7fffffu;
        case 8: return s | (uint32_t) (rnd() % 254 + 1) << 23 | f;
        default: return s | (uint32_t) (rnd() % 4 + 126) << 23 | f;
    }
}

static uint64_t
rnd_f64(void)
{
    uint64_t s = (rnd() & 1) << 63, f = rnd_sig() >> 12;
    switch (rnd() % 12) {
        case 0: case 1: return s;
        case 2: return s | f;
        case 3: return s | 0x7ff0000000000000ull;
        case 4: return s | 0x7ff8000000000000ull | f;
        case 5: return s | 0x7ff0000000000000ull | (f & 0x7ffffffffffffull);
        case 6: return s | 0x0010000000000000ull;
        case 7: return s | 0x7fefffffffffffffull;
        case 8: return s | (rnd() % 2046 + 1) << 52 | f;
        default: return s | (rnd() % 4 + 1022) << 52 | f;
    }
}

static void
rnd_x80(uint16_t *se, uint64_t *m)
{
    uint16_t s = (uint16_t) ((rnd() & 1) << 15);
    uint64_t f = rnd_sig(), top = 1ull << 63;
    switch (rnd() % 16) {
        case 0: case 1: *se = s; *m = 0; break;
        case 2: *se = s; *m = f & ~top; break;             /* denormal */
        case 3: *se = s; *m = f | top; break;              /* pseudo-denormal */
        case 4: *se = s | 0x7fff; *m = top; break;         /* infinity */
        case 5: *se = s | 0x7fff; *m = f | top | top >> 1; break;
        case 6: *se = s | 0x7fff; *m = (f | top) & ~(top >> 1); break;
        case 7: *se = s | 0x7fff; *m = f & ~top; break;    /* pseudo-NaN, pseudo-infinity */
        case 8: *se = (uint16_t) (s | (rnd() % 0x7ffe + 1)); *m = f & ~top; break; /* unnormal */
        case 9: *se = (uint16_t) (s | (rnd() % 2 ? 1 : 0x7ffe)); *m = f | top; break;
        case 10: *se = (uint16_t) (s | (rnd() % 0x7ffe + 1)); *m = f | top; break;
        default: *se = (uint16_t) (s | (rnd() % 4 + 0x3ffe)); *m = f | top; break;
    }
}

/* b's value as an extended one, a step away or its sign changed at times */
static void
near(uint16_t *se, uint64_t *m)
{
    switch (rnd() % 6) {
        case 0: *m += 1; break;
        case 1: *m -= 1; break;
        case 2: *se ^= 0x8000; break;
        case 3: *se += 1; break;
        default: break;
    }
}

static void
rnd_make(void)
{
    static const uint8_t reg[6][2] = { { 0xd8, 0xd0 }, { 0xd8, 0xd8 }, { 0xde, 0xd9 }, { 0xdd, 0xe0 }, { 0xdd, 0xe8 }, { 0xda, 0xe9 } };
    const char *e = getenv("SC_SEED");

    g_nrnd = 0;
    if (!e)
        return;
    g_rs   = 0x123456789abcdefull * (strtoull(e, NULL, 0) + 1) | 1;
    g_nrnd = 3000;
    g_rnd  = realloc(g_rnd, (size_t) g_nrnd * 6 * sizeof(uint32_t));
    for (int i = 0; i < g_nrnd; i++) {
        uint32_t *r    = &g_rnd[i * 6]; /* form, operand b, a, b 80, flags, EAX */
        const int form = (int) (rnd() % 14);
        uint16_t  se, bse = 0;
        uint64_t  m, bm = 0;

        rnd_x80(&se, &m);
        r[0] = (uint32_t) form;
        if (form < 8) {
            const int pop = form & 1;
            if (form < 2) {
                uint32_t v = rnd_f32();
                r[1] = c32(v); r[0] = 0xd8 | (2 + pop) << 8;
                bse = (uint16_t) ((v >> 16 & 0x8000) | ((v & 0x7fffffff) ? (v >> 23 & 0xff) + 0x3f80 : 0)); bm = (v & 0x7fffffff) ? 1ull << 63 | (uint64_t) (v & 0x7fffff) << 40 : 0;
            } else if (form < 4) {
                uint64_t v = rnd_f64();
                r[1] = c64(v); r[0] = 0xdc | (2 + pop) << 8;
                bse = (uint16_t) ((v >> 48 & 0x8000) | ((v << 1) ? (v >> 52 & 0x7ff) + 0x3c00 : 0)); bm = (v << 1) ? 1ull << 63 | (v & 0xfffffffffffffull) << 11 : 0;
            } else {
                int32_t  v = (rnd() % 3) ? (int32_t) (rnd() % 5) - 2 : (int32_t) rnd();
                uint32_t a;
                if (form < 6) v = (int16_t) v;
                a = v < 0 ? 0u - (uint32_t) v : (uint32_t) v;
                r[1] = (form < 6) ? c16((uint16_t) v) : c32((uint32_t) v);
                r[0] = (form < 6 ? 0xdeu : 0xdau) | (2 + pop) << 8;
                if (a) { int z = __builtin_clz(a); bse = (uint16_t) ((v < 0 ? 0x8000 : 0) | (0x401e - z)); bm = (uint64_t) (a << z) << 32; }
            }
        } else {
            const int st = (form == 10 || form == 13) ? 1 : (int) (rnd() % 4);
            rnd_x80(&bse, &bm);
            r[0] = 0x10000u | reg[form - 8][0] | (uint32_t) (reg[form - 8][1] + ((form == 10 || form == 13) ? 0 : st)) << 8 | (uint32_t) st << 24;
            r[3] = c80(bse, bm);
        }
        if (rnd() & 1) { se = bse; m = bm; near(&se, &m); }
        r[2] = c80(se, m);
        r[4] = (rnd() % 24) ? 0 : (uint32_t) (rnd() % 3 + 1); /* empty: ST(0), ST(st), all */
        r[5] = (uint32_t) rnd();
    }
}

static void
body_rnd(void)
{
    for (int i = 0; i < g_nrnd; i++) {
        const uint32_t *r  = &g_rnd[i * 6];
        const int       st = (int) (r[0] >> 24);

        label("random %d: %x a %x b %x empty %u", i, r[0], r[2], (r[0] & 0x10000) ? r[3] : r[1], r[4]);
        if (r[0] & 0x10000) {
            for (int k = 3; k > 0; k--)
                FLD80(k == st || !st ? r[3] : r[2]);
        }
        FLD80(r[2]);
        if (r[4] & 1) r2(0xdd, 0xc0);
        if (r[4] & 2) r2(0xdd, (uint8_t) (0xc0 + st));
        e8(0xb8); e32(r[5]); /* MOV EAX, imm32 */
        if (r[0] & 0x10000)
            r2((uint8_t) r[0], (uint8_t) (r[0] >> 8));
        else
            i_op((uint8_t) r[0], (int) (r[0] >> 8 & 7), r[1]);
        flags_out();
        m_op(0x89, R_EAX, R_ESI, g_o);
        g_o += 4;
        ffree_all();
        seq_end(16);
    }
}

static void
body_cmp(void)
{
    static const struct {
        uint8_t     opc;
        int         reg;
        int         kind; /* 0 m32, 1 m64, 2 m16int, 3 m32int */
        const char *name;
    } mem[] = {
        { 0xd8, 2, 0, "FCOM m32" },  { 0xd8, 3, 0, "FCOMP m32" }, { 0xdc, 2, 1, "FCOM m64" },
        { 0xdc, 3, 1, "FCOMP m64" }, { 0xde, 2, 2, "FICOM m16" }, { 0xda, 3, 3, "FICOMP m32" },
    };
    static const struct {
        uint8_t     a, b;
        const char *name;
    } reg[] = {
        { 0xd8, 0xd1, "FCOM ST(1)" },  { 0xd8, 0xd9, "FCOMP ST(1)" },  { 0xde, 0xd9, "FCOMPP" },
        { 0xdd, 0xe1, "FUCOM ST(1)" }, { 0xdd, 0xe9, "FUCOMP ST(1)" }, { 0xda, 0xe9, "FUCOMPP" },
    };

    for (int m = 0; m < (g_nrnd ? 0 : NV(mem)); m++) {
        const cval_t *bs = (mem[m].kind == 0) ? g_cb32 : (mem[m].kind == 1) ? g_cb64 : (mem[m].kind == 2) ? g_cbi16 : g_cbi32;
        const int     nb = (mem[m].kind == 0) ? g_ncb32 : (mem[m].kind == 1) ? g_ncb64 : (mem[m].kind == 2) ? g_ncbi16 : g_ncbi32;

        for (int j = 0; j < nb; j++)
            for (int i = 0; i < g_nca; i++) {
                label("%s: %s, %s", mem[m].name, g_ca[i].name, bs[j].name);
                FLD80(g_ca[i].off);
                i_op(mem[m].opc, mem[m].reg, bs[j].off);
                flags_out();
                ffree_all();
                seq_end(32);
            }
    }
    for (int m = 0; m < (g_nrnd ? 0 : NV(reg)); m++)
        for (int j = 0; j < g_nca; j++)
            for (int i = 0; i < g_nca; i++) {
                label("%s: %s, %s", reg[m].name, g_ca[i].name, g_ca[j].name);
                FLD80(g_ca[j].off);
                FLD80(g_ca[i].off);
                r2(reg[m].a, reg[m].b);
                flags_out();
                ffree_all();
                seq_end(32);
            }
    for (int i = 0; i < g_nca; i++) {
        label("FTST, FXAM: %s", g_ca[i].name);
        FLD80(g_ca[i].off);
        r2(0xd9, 0xe4); /* FTST */
        flags_out();
        r2(0xd9, 0xe5); /* FXAM */
        flags_out();
        ffree_all();
        seq_end(32);
    }
    if (g_nrnd) {
        body_rnd();
        body_end();
        return;
    }
    label("FXAM, FTST, FCOM empty");
    r2(0xd9, 0xe5);
    flags_out();
    r2(0xd9, 0xe4);
    flags_out();
    r2(0xd8, 0xd1);
    flags_out();
    body_end();
}

static void
setup_pm32_x87_sf_cmp(void)
{
    sf_begin(0);
    g_nca = g_ncb32 = g_ncb64 = g_ncbi16 = g_ncbi32 = 0;
    ADD(g_ca, g_nca, cnum(0, 1, 0), "1.0");
    ADD(g_ca, g_nca, cnum(1, 1, 0), "-1.0");
    ADD(g_ca, g_nca, cnum(0, 1, 1), "2.0");
    ADD(g_ca, g_nca, cnum(0, 0, 0), "+0");
    ADD(g_ca, g_nca, cnum(1, 0, 0), "-0");
    ADD(g_ca, g_nca, c80(0x7fff, 0xc000000000000000ull), "QNaN");
    ADD(g_ca, g_nca, c80(0x7fff, 0x8000000000000001ull), "SNaN");
    ADD(g_ca, g_nca, c80(0x7fff, 0x8000000000000000ull), "+inf");
    ADD(g_ca, g_nca, c80(0xffff, 0x8000000000000000ull), "-inf");
    ADD(g_ca, g_nca, c80(0x0000, 0x0000000000000001ull), "x80 denormal");
    ADD(g_ca, g_nca, c80(0x4000, 0x4000000000000000ull), "unnormal");

    ADD(g_cb32, g_ncb32, c32(0x3f800000u), "1.0");
    ADD(g_cb32, g_ncb32, c32(0x40000000u), "2.0");
    ADD(g_cb32, g_ncb32, c32(0x80000000u), "-0");
    ADD(g_cb32, g_ncb32, c32(0x7fc00000u), "QNaN");
    ADD(g_cb32, g_ncb32, c32(0x7f800001u), "SNaN");
    ADD(g_cb32, g_ncb32, c32(0x7f800000u), "+inf");
    ADD(g_cb32, g_ncb32, c32(0x00000001u), "denormal");

    ADD(g_cb64, g_ncb64, c64(0x3ff0000000000000ull), "1.0");
    ADD(g_cb64, g_ncb64, c64(0xbff0000000000000ull), "-1.0");
    ADD(g_cb64, g_ncb64, c64(0x0000000000000000ull), "+0");
    ADD(g_cb64, g_ncb64, c64(0x7ff8000000000000ull), "QNaN");
    ADD(g_cb64, g_ncb64, c64(0x7ff0000000000001ull), "SNaN");
    ADD(g_cb64, g_ncb64, c64(0xfff0000000000000ull), "-inf");
    ADD(g_cb64, g_ncb64, c64(0x8000000000000001ull), "-denormal");

    ADD(g_cbi16, g_ncbi16, c16(0x0001), "1");
    ADD(g_cbi16, g_ncbi16, c16(0x0000), "0");
    ADD(g_cbi16, g_ncbi16, c16(0xffff), "-1");
    ADD(g_cbi32, g_ncbi32, c32(0x00000002u), "2");
    ADD(g_cbi32, g_ncbi32, c32(0x00000000u), "0");
    rnd_make();
    sf_program(body_cmp, 12 + 6);
}

/* --------------------------------------------------------------------------
 * pm32_x87_sf_fault: x87 memory operands on a page that is not present. The
 * #PF handler's FNSAVE must equal the one taken just before the instruction
 * (control, status and tag words, TOP, registers): nothing changes.
 * -------------------------------------------------------------------------- */
static uint32_t g_f_one, g_f_15, g_f_big, g_f_tiny, g_f_qnan, g_f_snan, g_f_1e10, g_f_25, g_f_zero32, g_f_third;

/* Before X: FWAIT (a pending exception is taken first), the before-image
   (FNSAVE + FRSTOR), the resume address; then X, which faults. CR2 is
   checked against [cr2, cr2_hi]: for an access across the page boundary
   86Box (interpreter and recompiler alike) reports a byte of the access
   past the boundary, not the first one as the processor does. */
static void
fault_seq(const char *name, int wait, uint32_t cr2, uint32_t cr2_hi, void (*x)(uint32_t), uint32_t disp)
{
    uint32_t resume_imm;

    label("fault: %s", name);
    if (wait)
        FWAIT();
    if (!g_tail) {
        if (g_nfaults == SF_MAX_FAULTS) {
            fprintf(stderr, "ERROR: too many fault sequences\n");
            exit(1);
        }
        g_fault_before[g_nfaults] = g_o;
        g_fault_cr2[g_nfaults]    = cr2;
        g_fault_cr2_hi[g_nfaults] = cr2_hi;
        g_fault_name[g_nfaults]   = name;
    }
    dump();
    r2(0xc7, 0x05); e32(SF_RESUME); resume_imm = xb_here(&g_b); e32(0);
    g_fault_eip[g_tail][g_tail ? g_ntail_faults++ : g_nfaults++] = xb_pc(&g_b);
    x(disp);
    harness_mem_w32(SF_CODE + resume_imm, xb_pc(&g_b));
    SW();
    ffree_all();
    FWAIT();
}

static uint8_t g_x_opc;
static int     g_x_reg;

static void
x_edi(uint32_t disp)
{
    m_op(g_x_opc, g_x_reg, R_EDI, disp);
}

#define FAULT(nm, wait, opc, reg, disp)                                     \
    do {                                                                    \
        g_x_opc = (opc);                                                    \
        g_x_reg = (reg);                                                    \
        fault_seq((nm), (wait), SF_FAULT_PAGE + (uint32_t) (disp),          \
                  SF_FAULT_PAGE + (uint32_t) (disp), x_edi, (uint32_t) (disp)); \
    } while (0)

static void
body_fault(void)
{
    /* Stores */
    FLD80(g_f_15);
    FAULT("FSTP m32", 1, 0xd9, 3, 0x10);
    FLD80(g_f_15);
    FAULT("FSTP m64", 1, 0xdd, 3, 0x20);
    FLD80(g_f_15);
    FAULT("FSTP m80", 1, 0xdb, 7, 0x30);
    FLD80(g_f_big);
    FAULT("FST m32 overflow", 1, 0xd9, 2, 0x40);
    FLD80(g_f_tiny);
    FAULT("FSTP m32 underflow", 1, 0xd9, 3, 0x44);
    FLD80(g_f_qnan);
    FAULT("FIST m16 NaN", 1, 0xdf, 2, 0x48);
    FLD80(g_f_1e10);
    FAULT("FISTP m32 out of range", 1, 0xdb, 3, 0x4c);
    FLD80(g_f_25);
    FAULT("FISTP m64 2.5", 1, 0xdf, 7, 0x50);
    FLD80(g_f_snan);
    g_x_opc = 0xdb;
    g_x_reg = 7;
    fault_seq("FSTP m80 across the page", 1, SF_FAULT_PAGE, SF_FAULT_PAGE + 3, x_edi, (uint32_t) -6);
    FAULT("FSTP m32, ST(0) empty", 1, 0xd9, 3, 0x54);
    save_reset();

    /* Stores across the page boundary, the second page not present: no
       byte written (post_fault checks the first page's end), the state
       unchanged; 1.5 is exact in every format, 1/3 is not */
    g_x_opc = 0xdd;
    g_x_reg = 2;
    FLD80(g_f_15);
    fault_seq("FST m64 1.5 across the page", 1, SF_FAULT_PAGE, SF_FAULT_PAGE + 3, x_edi, (uint32_t) -4);
    FLD80(g_f_third);
    fault_seq("FST m64 1/3 across the page", 1, SF_FAULT_PAGE, SF_FAULT_PAGE + 3, x_edi, (uint32_t) -4);
    g_x_reg = 3;
    FLD80(g_f_15);
    fault_seq("FSTP m64 1.5 across the page", 1, SF_FAULT_PAGE, SF_FAULT_PAGE + 7, x_edi, (uint32_t) -1);
    FLD80(g_f_third);
    fault_seq("FSTP m64 1/3 across the page", 1, SF_FAULT_PAGE, SF_FAULT_PAGE + 1, x_edi, (uint32_t) -7);
    g_x_opc = 0xdf;
    g_x_reg = 7;
    FLD80(g_f_25);
    fault_seq("FISTP m64 2.5 across the page", 1, SF_FAULT_PAGE, SF_FAULT_PAGE + 3, x_edi, (uint32_t) -4);
    FLD80(g_f_1e10);
    fault_seq("FISTP m64 1e10 across the page", 1, SF_FAULT_PAGE, SF_FAULT_PAGE + 5, x_edi, (uint32_t) -2);
    g_x_opc = 0xd9;
    g_x_reg = 3;
    FLD80(g_f_third);
    fault_seq("FSTP m32 1/3 across the page", 1, SF_FAULT_PAGE, SF_FAULT_PAGE + 1, x_edi, (uint32_t) -2);
    g_x_opc = 0xdb;
    g_x_reg = 2;
    FLD80(g_f_1e10);
    fault_seq("FIST m32 across the page", 1, SF_FAULT_PAGE, SF_FAULT_PAGE + 2, x_edi, (uint32_t) -1);
    save_reset();

    /* Arithmetic (compiled for softfloat), compares and loads */
    FLD80(g_f_one);
    FAULT("FADD m64", 1, 0xdc, 0, 0x58);
    FLD80(g_f_one);
    FAULT("FIADD m16", 1, 0xde, 0, 0x60);
    FLD80(g_f_15);
    FAULT("FDIVR m32", 1, 0xd8, 7, 0x64);
    FLD80(g_f_15);
    FAULT("FIMUL m32", 1, 0xda, 1, 0x68);
    FLD80(g_f_one);
    g_x_opc = 0xdc;
    g_x_reg = 4;
    fault_seq("FSUB m64 across the page", 1, SF_FAULT_PAGE, SF_FAULT_PAGE + 3, x_edi, (uint32_t) -4);
    FAULT("FMUL m64, ST(0) empty", 1, 0xdc, 1, 0x6c);
    FLD80(g_f_one);
    FAULT("FCOM m64", 1, 0xdc, 2, 0x70);
    FLD80(g_f_one);
    FAULT("FLD m32", 1, 0xd9, 0, 0x78);
    FAULT("FLD m64", 1, 0xdd, 0, 0x80);
    FAULT("FLD m80", 1, 0xdb, 5, 0x90);
    FAULT("FILD m16", 1, 0xdf, 0, 0xa0);
    FAULT("FILD m32", 1, 0xdb, 0, 0xa4);
    FAULT("FILD m64", 1, 0xdf, 5, 0xa8);
    save_reset();

    /* Operands that end at the last byte before the page: no #PF (a load
       wider than the operand would take one) */
    label("operands ending at the page boundary");
    FLD80(g_f_15);
    m_op(0xde, 0, R_EDI, (uint32_t) -2); SW(); /* FIADD m16 */
    m_op(0xde, 1, R_EDI, (uint32_t) -2); SW(); /* FIMUL m16 */
    m_op(0xde, 7, R_EDI, (uint32_t) -2); SW(); /* FIDIVR m16 */
    m_op(0xda, 4, R_EDI, (uint32_t) -4); SW(); /* FISUB m32 */
    m_op(0xd8, 0, R_EDI, (uint32_t) -4); SW(); /* FADD m32 */
    m_op(0xdc, 5, R_EDI, (uint32_t) -8); SW(); /* FSUBR m64 */
    m_op(0xde, 2, R_EDI, (uint32_t) -2); SW(); /* FICOM m16 */
    FSTP80(); SW();
    m_op(0xdf, 0, R_EDI, (uint32_t) -2); SW(); /* FILD m16 */
    FSTP80(); SW();
    ffree_all();
    save_reset();

    /* Control and environment, the no-wait ones with an exception pending
       when ZE is unmasked */
    FLD80(g_f_one);
    i_op(0xd8, 6, g_f_zero32); /* FDIV m32 0: ZE */
    FAULT("FNSTSW m16", 0, 0xdd, 7, 0xb0);
    FLD80(g_f_one);
    i_op(0xd8, 6, g_f_zero32);
    FAULT("FNSTCW", 0, 0xd9, 7, 0xb4);
    FLD80(g_f_one);
    i_op(0xd8, 6, g_f_zero32);
    FAULT("FNSTENV", 0, 0xd9, 6, 0xc0);
    FLD80(g_f_one);
    i_op(0xd8, 6, g_f_zero32);
    FAULT("FNSAVE", 0, 0xdd, 6, 0x100);
    FLD80(g_f_15);
    FAULT("FLDCW", 1, 0xd9, 5, 0xb8);
    FLD80(g_f_15);
    FAULT("FLDENV", 1, 0xd9, 4, 0x200);
    FLD80(g_f_15);
    FAULT("FRSTOR", 1, 0xdd, 4, 0x300);
    body_end();
}

/* Every case: the logs did not overflow; with --verbose, what was taken */
static int
post_logs(const validate_case_t *tc, const char *side, const uint8_t *mem)
{
    const uint32_t mf = *(const uint32_t *) (mem + (SF_MF_PTR - SF_WIN));
    const uint32_t pf = *(const uint32_t *) (mem + (SF_PF_PTR - SF_WIN));

    const uint32_t u0 = *(const uint32_t *) (mem + (SF_UNEXP_ESP0 - SF_WIN));
    const uint32_t u4 = *(const uint32_t *) (mem + (SF_UNEXP_ESP4 - SF_WIN));

    if (harness_verbose)
        printf("  [%s] %s: %u #MF, %u #PF, %d iterations of 0x%x output bytes, code 0x%x bytes\n",
               tc->name, side, (mf - SF_MF_LOG) / SF_MF_ENTRY, (pf - SF_PF_LOG) / SF_PF_ENTRY,
               SF_NCW + 1, g_stride, xb_here(&g_b));
    if (u0 || u4)
        fprintf(stderr, "  [%s] %s: unexpected exception, [ESP]=%08x [ESP+4]=%08x (code at 0x%08x)\n",
                tc->name, side, u0, u4, SF_CODE);
    if (mf >= SF_MF_END) {
        fprintf(stderr, "  FAIL [%s] %s: #MF log full\n", tc->name, side);
        return 1;
    }
    return 0;
}

/* Every #PF entry: the instruction it names (EIP) and the iteration it was
   taken in (ESI), the state in the handler equal to the before-image (control,
   status and tag words, TOP, the registers) and CR2 as expected. Each
   instruction faults in every iteration with all exceptions masked; with
   some unmasked it may raise its exception, as #MF, without reaching memory
   (then the next waiting instruction takes the #MF). */
static int
post_fault(const validate_case_t *tc, const char *side, const uint8_t *mem)
{
    const uint32_t ptr  = *(const uint32_t *) (mem + (SF_PF_PTR - SF_WIN));
    const uint32_t n    = (ptr - SF_PF_LOG) / SF_PF_ENTRY;
    int            errs = post_logs(tc, side, mem);
    uint64_t       seen[SF_MAX_FAULTS];

    memset(seen, 0, sizeof(seen));
    for (uint32_t a = SF_GUARD; a < SF_FAULT_PAGE; a++) {
        if (mem[a - SF_WIN]) {
            fprintf(stderr, "  FAIL [%s] %s: byte at %08x written by a store that faulted on the next page\n",
                    tc->name, side, a);
            errs++;
            break;
        }
    }
    for (uint32_t k = 0; k < n; k++) {
        const uint8_t *entry = mem + (SF_PF_LOG - SF_WIN) + k * SF_PF_ENTRY;
        uint32_t       cr2, eip, esi, it;
        int            f = -1;

        memcpy(&cr2, entry + 108, 4);
        memcpy(&eip, entry + 116, 4);
        memcpy(&esi, entry + 120, 4);
        it = (esi - SF_OUT) / g_stride;
        for (int i = 0; i < g_nfaults; i++)
            if (eip == g_fault_eip[it == SF_NCW][i])
                f = i;
        if (f < 0 || it > SF_NCW || (esi - SF_OUT) % g_stride) {
            if (errs++ < 8)
                fprintf(stderr, "  FAIL [%s] %s: #PF %u at EIP %08x ESI %08x is not one of the faulting instructions\n",
                        tc->name, side, k, eip, esi);
            continue;
        }
        seen[f] |= 1ull << it;

        const uint8_t *before = mem + (SF_OUT - SF_WIN) + it * g_stride + g_fault_before[f];
        /* The double-based FPU can leave B (status bit 15) set with ES
           clear; a waiting instruction clears it on entry, before its
           operand faults. Its status is otherwise unchanged. */
        uint8_t        sw_hi_mask = harness_softfloat ? 0xff : 0x7f;
        if (memcmp(entry, before, 5) || ((entry[5] ^ before[5]) & sw_hi_mask) || memcmp(entry + 6, before + 6, 6) || memcmp(entry + 28, before + 28, 80) || cr2 < g_fault_cr2[f] || cr2 > g_fault_cr2_hi[f]) {
            if (errs++ < 8)
                fprintf(stderr, "  FAIL [%s] %s: %s, iteration %u (cw %04x): state changed by the faulting instruction: "
                        "CW %04x->%04x SW %04x->%04x TW %04x->%04x, CR2 %08x (expected %08x)\n",
                        tc->name, side, g_fault_name[f], it, g_cw[(it < SF_NCW) ? it : (uint32_t) g_tail_cw],
                        *(const uint16_t *) before, *(const uint16_t *) entry,
                        *(const uint16_t *) (before + 4), *(const uint16_t *) (entry + 4),
                        *(const uint16_t *) (before + 8), *(const uint16_t *) (entry + 8),
                        cr2, g_fault_cr2[f]);
        }
    }
    for (int f = 0; f < g_nfaults; f++) {
        const uint64_t masked = 0xfffull; /* iterations 0-11: every exception masked */

        if ((seen[f] & masked) != masked) {
            if (errs++ < 8)
                fprintf(stderr, "  FAIL [%s] %s: %s did not fault with every exception masked (iterations %03llx)\n",
                        tc->name, side, g_fault_name[f], (unsigned long long) (seen[f] & masked));
        }
        if (harness_verbose && seen[f] != (1ull << (SF_NCW + 1)) - 1)
            printf("  [%s] %s: %s faulted in iterations %010llx\n", tc->name, side, g_fault_name[f],
                   (unsigned long long) seen[f]);
    }
    return errs;
}

static void
setup_pm32_x87_sf_fault(void)
{
    sf_begin(1);
    g_f_one    = cnum(0, 1, 0);
    g_f_15     = cnum(0, 3, -1);
    g_f_big    = cnum(0, 1, 200);
    g_f_tiny   = cnum(0, 1, -200);
    g_f_qnan   = c80(0x7fff, 0xc000000000000000ull);
    g_f_snan   = c80(0x7fff, 0x8000000000000001ull);
    g_f_1e10   = cnum(0, 10000000000ull, 0);
    g_f_25     = cnum(0, 5, -1);
    g_f_zero32 = c32(0);
    g_f_third  = c80(0x3ffd, 0xaaaaaaaaaaaaaaabull);
    sf_program(body_fault, 24 + 2);
}

/* --------------------------------------------------------------------------
 * pm32_x87_sf_mmx: MMX and x87 sharing the registers: MMX writes then
 * FNSAVE/FNSTENV (exponent FFFFh, tags), EMMS, x87 on MMX state
 * -------------------------------------------------------------------------- */
static uint32_t g_m_a, g_m_b, g_m_15, g_m_m2, g_m_third;

static void
body_mmx(void)
{
    label("MMX writes after x87");
    FLD80(g_m_15);
    FLD80(g_m_m2);
    m_op0f(0x6f, 0, R_EBX, g_m_a);      /* MOVQ MM0, [a] */
    SW();
    dump();
    e8(0xb8); e32(0x01020304u);         /* MOV EAX, imm */
    r2(0x0f, 0x6e); e8(0xc8);           /* MOVD MM1, EAX */
    r2(0x0f, 0xfc); e8(0xc1);           /* PADDB MM0, MM1 */
    m_op0f(0x7f, 0, R_ESI, g_o);        /* MOVQ [o], MM0 */
    g_o += 8;
    fnstenv_o();
    r2(0x0f, 0x77);                     /* EMMS */
    fnstenv_o();
    SW();
    r2(0xd9, 0xe8);                     /* FLD1 */
    SW();
    FSTP80();
    save_reset();

    label("x87 on MMX registers");
    m_op0f(0x6f, 3, R_EBX, g_m_a);      /* MOVQ MM3, [a] */
    m_op0f(0x6f, 5, R_EBX, g_m_b);      /* MOVQ MM5, [b] */
    r2(0xd9, 0xe8); SW();               /* FLD1: overflow, every tag valid */
    r2(0xd9, 0xcb); SW();               /* FXCH ST(3) */
    r2(0xd8, 0xc5); SW();               /* FADD ST, ST(5) */
    r2(0xd9, 0xcd); SW();               /* FXCH ST(5) */
    dump();
    FSTP80(); FSTP80(); SW();
    r2(0x0f, 0x77);                     /* EMMS */
    save_reset();

    label("MMX reads x87 registers");
    FLD80(g_m_15);
    FLD80(g_m_third);
    m_op0f(0x7f, 7, R_ESI, g_o);        /* MOVQ [o], MM7 */
    g_o += 8;
    m_op0f(0x7f, 6, R_ESI, g_o);        /* MOVQ [o], MM6 */
    g_o += 8;
    m_op0f(0x7e, 6, R_ESI, g_o);        /* MOVD [o], MM6 */
    g_o += 4;
    SW();
    dump();
    r2(0x0f, 0x77);                     /* EMMS */
    fnstenv_o();
    r2(0xd9, 0xe8);                     /* FLD1 */
    r2(0xd8, 0xc1); SW();               /* FADD ST, ST(1): empty */
    save_reset();

    label("EMMS then x87");
    r2(0xd9, 0xee);                     /* FLDZ */
    m_op0f(0x6f, 0, R_EBX, g_m_b);      /* MOVQ MM0, [b] */
    r2(0x0f, 0x77);                     /* EMMS */
    r2(0xd9, 0xe8);                     /* FLD1 */
    r2(0xd8, 0xc1); SW();               /* FADD ST, ST(1): empty */
    r2(0xd9, 0xc9); SW();               /* FXCH ST(1) */
    m_op0f(0x6f, 2, R_EBX, g_m_a);      /* MOVQ MM2, [a]: left for the tail's snapshot */
    body_end();
}

static void
setup_pm32_x87_sf_mmx(void)
{
    sf_begin(0);
    g_m_a     = c64(0x0123456789abcdefull);
    g_m_b     = c64(0x8000000000000001ull);
    g_m_15    = cnum(0, 3, -1);
    g_m_m2    = cnum(1, 1, 1);
    g_m_third = c80(0x3ffd, 0xaaaaaaaaaaaaaaabull);
    sf_program(body_mmx, 12 + 7);
}

/* --------------------------------------------------------------------------
 * pm32_x87_sf_ferr_*: CR0.NE clear, so an unmasked exception asserts FERR#
 * (IRQ 13) instead of #MF. The harness counts IRQ 13 into SF_FERR_COUNT
 * (nothing is delivered); the guest copies the count after the instruction
 * and after the FNSTSW that follows it (a no-wait instruction asserts FERR#
 * for an error not yet reported), then FNCLEX lowers it: a waiting
 * instruction would wait for IGNNE# forever. When FERR# goes up depends on
 * the processor (x87_ferr.c): the Pentium, the 486 and the Pentium Pro
 * each have a case.
 * -------------------------------------------------------------------------- */
static uint32_t g_e_third, g_e_15, g_e_big, g_e_tiny, g_e_qnan, g_e_snan, g_e_1e10, g_e_25, g_e_f64, g_e_zero32;

static void
ferr_count_out(void)
{
    e8(0xa1); e32(SF_FERR_COUNT);  /* MOV EAX, [count] */
    m_op(0x89, R_EAX, R_ESI, g_o); /* MOV [o], EAX */
    g_o += 4;
}

static void
ferr_end(void)
{
    ferr_count_out();
    SW();
    ferr_count_out();
    FNCLEX();
    ffree_all();
    seq_end(8);
}

static void
body_ferr(void)
{
    label("FERR#: FST m32 1/3");
    FLD80(g_e_third); FST32(); ferr_end();
    label("FERR#: FST m64 1/3");
    FLD80(g_e_third); FST64(); ferr_end();
    label("FERR#: FSTP m64 1/3");
    FLD80(g_e_third); FSTP64(); ferr_end();
    label("FERR#: FST m64 1.5, FSTP m64 1.5");
    FLD80(g_e_15); FST64(); FSTP64(); ferr_end();
    label("FERR#: FST m32 overflow");
    FLD80(g_e_big); FST32(); ferr_end();
    label("FERR#: FSTP m32 underflow");
    FLD80(g_e_tiny); FSTP32(); ferr_end();
    label("FERR#: FIST m16 QNaN");
    FLD80(g_e_qnan); FIST16(); ferr_end();
    label("FERR#: FISTP m32 1e10");
    FLD80(g_e_1e10); FISTP32(); ferr_end();
    label("FERR#: FISTP m64 2.5");
    FLD80(g_e_25); FISTP64(); ferr_end();
    label("FERR#: FSTP m64 SNaN");
    FLD80(g_e_snan); FSTP64(); ferr_end();
    label("FERR#: FST m64, ST(0) empty");
    FST64(); ferr_end();
    label("FERR#: FST ST(1), ST(0) empty");
    r2(0xdd, 0xd1); ferr_end();
    label("FERR#: FADD m64 1/3 + 3");
    FLD80(g_e_third); i_op(0xdc, 0, g_e_f64); ferr_end();
    label("FERR#: FDIV m32 0");
    FLD80(g_e_15); i_op(0xd8, 6, g_e_zero32); ferr_end();
    label("FERR#: FLD m64 onto a full stack");
    for (int i = 0; i < 8; i++)
        r2(0xd9, 0xe8);            /* FLD1 x8 */
    FLD64(g_e_f64); ferr_end();
    label("FERR#: FLD ST(1) empty");
    r2(0xd9, 0xc1); ferr_end();
    body_end();
}

static void
setup_pm32_x87_sf_ferr(void)
{
    sf_begin_ne(0, 0);
    harness_ferr_count = SF_FERR_COUNT;
    g_e_third  = c80(0x3ffd, 0xaaaaaaaaaaaaaaabull);
    g_e_15     = cnum(0, 3, -1);
    g_e_big    = cnum(0, 1, 200);
    g_e_tiny   = cnum(0, 1, -200);
    g_e_qnan   = c80(0x7fff, 0xc000000000000000ull);
    g_e_snan   = c80(0x7fff, 0x8000000000000001ull);
    g_e_1e10   = cnum(0, 10000000000ull, 0);
    g_e_25     = cnum(0, 5, -1);
    g_e_f64    = c64(0x4008000000000000ull); /* 3.0 */
    g_e_zero32 = c32(0);
    sf_program(body_ferr, 24 + 1);
}

#define SF_CASE(name, cpu, setup, mmx, post) \
    { name, cpu, setup, SF_WIN, SF_WIN_END - SF_WIN, 1, mmx, SF_MAX_CYCLES, VALIDATE_MODE_BOTH, post, sf_describe }

const validate_case_t g_validate_cases_sf[] = {
    SF_CASE("pm32_x87_sf_ldst", "pentium_p55c", setup_pm32_x87_sf_ldst, 0, post_logs),
    SF_CASE("pm32_x87_sf_int", "pentium_p55c", setup_pm32_x87_sf_int, 0, post_logs),
    SF_CASE("pm32_x87_sf_stack", "pentium_p55c", setup_pm32_x87_sf_stack, 0, post_logs),
    SF_CASE("pm32_x87_sf_add", "pentium_p55c", setup_pm32_x87_sf_add, 0, post_logs),
    SF_CASE("pm32_x87_sf_muldiv", "pentium_p55c", setup_pm32_x87_sf_muldiv, 0, post_logs),
    SF_CASE("pm32_x87_sf_cmp", "pentium_p55c", setup_pm32_x87_sf_cmp, 0, post_logs),
    SF_CASE("pm32_x87_sf_fault", "pentium_p55c", setup_pm32_x87_sf_fault, 0, post_fault),
    SF_CASE("pm32_x87_sf_mmx", "pentium_p55c", setup_pm32_x87_sf_mmx, 1, post_logs),
    SF_CASE("pm32_x87_sf_ferr_p5", "pentium_p55c", setup_pm32_x87_sf_ferr, 0, post_logs),
    SF_CASE("pm32_x87_sf_ferr_486", "i486dx", setup_pm32_x87_sf_ferr, 0, post_logs),
    SF_CASE("pm32_x87_sf_ferr_p6", "pentiumpro", setup_pm32_x87_sf_ferr, 0, post_logs),
};
const size_t g_validate_cases_sf_count = sizeof(g_validate_cases_sf) / sizeof(g_validate_cases_sf[0]);
