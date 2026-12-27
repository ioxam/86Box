#ifndef _DYNAREC_HARNESS_H_
#define _DYNAREC_HARNESS_H_

#include <stdint.h>
#include <stddef.h>

/* Guest exit hooks (defined in harness_stubs.c) */
extern volatile int      harness_done;
extern volatile uint8_t  harness_exit_code;
extern volatile uint32_t harness_io_sink;
extern volatile uint64_t harness_exit_tsc;
/* Periodic timer in harness_stubs.c's timer_process(): 0 = none */
extern uint64_t harness_timer_period;
extern uint64_t harness_timer_hash;
extern volatile int32_t  harness_cycles_left;
/* A second thread that moves the link epoch while compiled code runs, as a
   video card's FIFO thread does when it rebuilds its mappings. The rebuild
   itself is left out: its flush of the write lookup can run between
   writememll()'s test of page_lookup and its use, and crash. */
extern int harness_remap_thread;
/* harness_stubs.c */
extern void harness_overlay_init(void);
extern void harness_overlay_set(int on);
/* What the link epoch starts every compiled pass at, to see it wrap; 0 = as
   it is */
extern uint32_t harness_link_epoch;

/* Snapshot of guest architectural state for interpreter vs dynarec comparison */
typedef struct guest_state_snapshot_t {
    uint32_t regs[8];
    uint32_t eip;
    uint32_t eflags;
    uint16_t npxc;
    uint16_t npxs;
    int      top;
    double   st[8];
    uint8_t  tag[8];
    uint64_t mm[8];
    uint8_t  exit_code;
    int      halted;
    int      done; /* left by OUT 0xF0 (not the cycle limit) */
    /* The softfloat FPU (fpu_state), with fpu_softfloat */
    uint16_t sf_cwd;
    uint16_t sf_swd;
    uint16_t sf_tag;
    uint8_t  sf_tos;
    uint64_t sf_signif[8];
    uint16_t sf_signexp[8];
    uint32_t sf_fip;
    uint32_t sf_fdp;
    uint16_t sf_fcs;
    uint16_t sf_fds;
    uint16_t sf_foo;
} guest_state_snapshot_t;

/* Simple x86 byte emitter buffer targeting guest RAM */
typedef struct x86_buf_t {
    uint8_t *base;     /* host pointer to start of guest code buffer */
    uint32_t guest_pc; /* guest EIP/IP of base */
    uint32_t pos;      /* current byte offset */
    uint32_t cap;      /* buffer capacity */
} x86_buf_t;

static inline void
xb_init(x86_buf_t *b, uint8_t *host_ptr, uint32_t guest_pc, uint32_t cap)
{
    b->base     = host_ptr;
    b->guest_pc = guest_pc;
    b->pos      = 0;
    b->cap      = cap;
}

static inline uint32_t
xb_here(const x86_buf_t *b)
{
    return b->pos;
}

static inline uint32_t
xb_pc(const x86_buf_t *b)
{
    return b->guest_pc + b->pos;
}

static inline void
xb_u8(x86_buf_t *b, uint8_t v)
{
    b->base[b->pos++] = v;
}

static inline void
xb_u16(x86_buf_t *b, uint16_t v)
{
    b->base[b->pos++] = (uint8_t) (v & 0xff);
    b->base[b->pos++] = (uint8_t) ((v >> 8) & 0xff);
}

static inline void
xb_u32(x86_buf_t *b, uint32_t v)
{
    b->base[b->pos++] = (uint8_t) (v & 0xff);
    b->base[b->pos++] = (uint8_t) ((v >> 8) & 0xff);
    b->base[b->pos++] = (uint8_t) ((v >> 16) & 0xff);
    b->base[b->pos++] = (uint8_t) ((v >> 24) & 0xff);
}

static inline void
xb_bytes(x86_buf_t *b, const uint8_t *src, size_t n)
{
    for (size_t i = 0; i < n; i++)
        b->base[b->pos++] = src[i];
}

/* Emit OUT 0xF0, AL (clean guest exit sentinel) + HLT fallback */
static inline void
xb_exit(x86_buf_t *b, uint8_t code)
{
    xb_u8(b, 0xb0); /* MOV AL, imm8 */
    xb_u8(b, code);
    xb_u8(b, 0xe6); /* OUT 0xF0, AL */
    xb_u8(b, 0xf0);
    xb_u8(b, 0xf4); /* HLT */
}

/* Patch 8-bit relative branch displacement at disp_off to target_off */
static inline void
xb_patch_rel8(x86_buf_t *b, uint32_t disp_off, uint32_t target_off)
{
    int32_t rel = (int32_t) target_off - (int32_t) (disp_off + 1);
    b->base[disp_off] = (uint8_t) (int8_t) rel;
}

/* Patch 32-bit relative branch displacement at disp_off to target_off */
static inline void
xb_patch_rel32(x86_buf_t *b, uint32_t disp_off, uint32_t target_off)
{
    int32_t rel = (int32_t) target_off - (int32_t) (disp_off + 4);
    b->base[disp_off + 0] = (uint8_t) (rel & 0xff);
    b->base[disp_off + 1] = (uint8_t) ((rel >> 8) & 0xff);
    b->base[disp_off + 2] = (uint8_t) ((rel >> 16) & 0xff);
    b->base[disp_off + 3] = (uint8_t) ((rel >> 24) & 0xff);
}

/* Patch 16-bit relative branch displacement at disp_off to target_off */
static inline void
xb_patch_rel16(x86_buf_t *b, uint32_t disp_off, uint32_t target_off)
{
    int32_t rel = (int32_t) target_off - (int32_t) (disp_off + 2);
    b->base[disp_off + 0] = (uint8_t) (rel & 0xff);
    b->base[disp_off + 1] = (uint8_t) ((rel >> 8) & 0xff);
}

/* Guest RAM helpers */
void     harness_mem_w8(uint32_t phys, uint8_t v);
void     harness_mem_w16(uint32_t phys, uint16_t v);
void     harness_mem_w32(uint32_t phys, uint32_t v);
void     harness_mem_w64(uint32_t phys, uint64_t v);
uint32_t harness_mem_r32(uint32_t phys);
uint64_t harness_mem_r64(uint32_t phys);
uint8_t *harness_ram_ptr(uint32_t phys);
extern uint32_t harness_ferr_count; /* guest dword counting IRQ 13 (FERR#), 0: none */

/* Machine lifecycle */
extern int harness_keep_code_cache;
extern int harness_dyn_passes;
extern int harness_pass; /* the pass run_passes is in, from 0 */
extern int harness_softfloat;    /* --softfloat: fpu_softfloat = 1 */
extern const char *harness_only;     /* --only: run the cases whose name contains it */
extern int         harness_verbose;  /* --verbose */
extern int         harness_strict;   /* --strict: keep the known default-FPU differences */
extern int         harness_sf_nosplit; /* --no-split: long blocks in the x87 cases */
extern uint64_t    harness_max_cycles; /* --max-cycles: every case's limit */
extern int         harness_x87_stats;       /* --x87-stats */
extern const char *harness_expect_compiled; /* --expect-compiled */
extern const char *harness_dump_dir; /* --dump: write each side's output window there */
void harness_init_machine(const char *cpu_family_name, uint32_t mem_mb);
void harness_reset_state(void);

/* CPU mode setups */
void harness_setup_real_mode(uint16_t cs_sel, uint16_t ip, uint16_t ds_sel, uint16_t ss_sel, uint16_t sp);
void harness_setup_pm16(uint32_t gdt_base, uint32_t code_base, uint32_t data_base, uint32_t stack_base, uint16_t ip, uint16_t sp);
void harness_setup_pm32(uint32_t gdt_base, uint32_t eip, uint32_t esp, int enable_paging, uint32_t unmapped_page_addr, uint32_t idt_base);
void harness_set_cr0_bits(uint32_t bits);
void harness_install_idt_gate32(uint32_t idt_base, int vec, uint16_t sel, uint32_t handler_eip, uint8_t dpl);
void harness_setup_v86(uint32_t gdt_base, uint32_t idt_base, uint32_t tss_base,
                       uint32_t ring0_esp, uint32_t gp_handler_eip,
                       uint16_t v86_cs, uint16_t v86_ip, uint16_t v86_ds, uint16_t v86_ss, uint16_t v86_sp);

/* Execution & state inspection */
uint64_t harness_run(int use_dynarec, uint64_t max_cycles);
void     harness_capture_state(guest_state_snapshot_t *out);
double   harness_wall_seconds(void);

/* Validation and workload entry points */
int dynarec_run_validation_suite(void);
/* Timing comparison: the TSC each pass of each timing case (and of the
   validation cases) ends at, interpreter and recompiler, on a list of CPUs;
   cpu_filter NULL for all. Its output is compared between two builds. */
int dynarec_run_timing_suite(const char *cpu_filter, const char *case_filter);
/* Random programs, seeds from to to - 1: a line each, compared between two
   builds as well (dynarec_random.h) */
int dynarec_run_random_programs(const char *cpu, uint64_t from, uint64_t to, int interp);
void dynarec_list_workloads(void);
int dynarec_run_workload_by_name(const char *name, double iter_scale, int print_profile_csv);
int dynarec_run_all_workloads(double iter_scale, int print_profile_csv);

#endif /* _DYNAREC_HARNESS_H_ */
