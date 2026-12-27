/*
 * Headless x86-64 dynarec execution harness driving 86Box's production
 * CPU, memory, and dynamic recompiler cores.
 */
#define _GNU_SOURCE
#include <pthread.h>
#include <stdatomic.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include <86box/86box.h>
#include <86box/mem.h>
#include <86box/timer.h>
#include <86box/pic.h>
#include <86box/plat_unused.h>
#include "cpu.h"
#include "x86.h"
#include "x86_flags.h"
#include "x86seg_common.h"
#include "x86seg.h"
#include "x87_sf.h"
#include "x87.h"
#include "codegen.h"
#include "codegen_public.h"
#include "codegen_backend.h"
#ifdef CODEGEN_BACKEND_HAS_BLOCK_LINK
#    include "codegen_link.h"
#endif
#include "dynarec_harness.h"

#if defined(__APPLE__) && defined(__aarch64__)
/* MAP_JIT pages are either writable or executable per thread: keep them
   writable outside harness_run() (codegen_init/codegen_reset write to them)
   and executable while guest code runs, as 86box.c and 386_dynarec.c do. */
static void
harness_jit_writable(int writable)
{
    if (__builtin_available(macOS 11.0, *))
        pthread_jit_write_protect_np(!writable);
}
#else
static void
harness_jit_writable(int writable)
{
    (void) writable;
}
#endif

extern const cpu_family_t cpu_families[];
extern int                cpu_use_dynarec;
extern int                cpu;
extern uint32_t           mem_size;
extern void               exec386_dynarec(int32_t cycs);

static int g_mem_inited     = 0;
static int g_codegen_inited = 0;

/* The opcode tables cpu_set() chose for the CPU: each case starts from them
   (the real-mode and V86 setups switch to the 386 tables, which would
   otherwise stay for the cases after them on the same CPU) */
static const OpFn *g_cpu_opcodes;
static const OpFn *g_cpu_opcodes_0f;
static const OpFn *g_cpu_dynarec_opcodes;
static const OpFn *g_cpu_dynarec_opcodes_0f;

/* --softfloat: the softfloat x87 (fpu_softfloat = 1) in place of the
   double-based one */
int harness_softfloat = 0;

double
harness_wall_seconds(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (double) ts.tv_sec + (double) ts.tv_nsec * 1e-9;
}

uint8_t *
harness_ram_ptr(uint32_t phys)
{
    return &ram[phys];
}

void
harness_mem_w8(uint32_t phys, uint8_t v)
{
    ram[phys] = v;
}

void
harness_mem_w16(uint32_t phys, uint16_t v)
{
    ram[phys + 0] = (uint8_t) (v & 0xff);
    ram[phys + 1] = (uint8_t) ((v >> 8) & 0xff);
}

void
harness_mem_w32(uint32_t phys, uint32_t v)
{
    ram[phys + 0] = (uint8_t) (v & 0xff);
    ram[phys + 1] = (uint8_t) ((v >> 8) & 0xff);
    ram[phys + 2] = (uint8_t) ((v >> 16) & 0xff);
    ram[phys + 3] = (uint8_t) ((v >> 24) & 0xff);
}

void
harness_mem_w64(uint32_t phys, uint64_t v)
{
    harness_mem_w32(phys, (uint32_t) (v & 0xffffffffu));
    harness_mem_w32(phys + 4, (uint32_t) (v >> 32));
}

uint32_t
harness_mem_r32(uint32_t phys)
{
    return (uint32_t) ram[phys] |
           ((uint32_t) ram[phys + 1] << 8) |
           ((uint32_t) ram[phys + 2] << 16) |
           ((uint32_t) ram[phys + 3] << 24);
}

uint64_t
harness_mem_r64(uint32_t phys)
{
    return (uint64_t) harness_mem_r32(phys) | ((uint64_t) harness_mem_r32(phys + 4) << 32);
}

static const cpu_family_t *
find_cpu_family(const char *internal_name)
{
    for (int i = 0; cpu_families[i].internal_name != NULL; i++) {
        if (strcmp(cpu_families[i].internal_name, internal_name) == 0)
            return &cpu_families[i];
    }
    return NULL;
}

static void
write_gdt_desc(uint32_t gdt_base, int index, uint32_t base, uint32_t limit, uint8_t access, uint8_t gran)
{
    uint32_t addr = gdt_base + (uint32_t) index * 8u;
    uint32_t lim  = limit;
    uint8_t  g    = gran;
    if (lim > 0xfffffu) {
        lim >>= 12;
        g |= 0x80; /* 4 KB granularity */
    }
    harness_mem_w16(addr + 0, (uint16_t) (lim & 0xffffu));
    harness_mem_w16(addr + 2, (uint16_t) (base & 0xffffu));
    harness_mem_w8(addr + 4, (uint8_t) ((base >> 16) & 0xffu));
    harness_mem_w8(addr + 5, access);
    harness_mem_w8(addr + 6, (uint8_t) (((lim >> 16) & 0x0fu) | (g & 0xf0u)));
    harness_mem_w8(addr + 7, (uint8_t) ((base >> 24) & 0xffu));
}

void
harness_init_machine(const char *cpu_family_name, uint32_t mem_mb)
{
    const cpu_family_t *fam = find_cpu_family(cpu_family_name);
    if (!fam) {
        fprintf(stderr, "ERROR: CPU family '%s' not found in cpu_families[]\n", cpu_family_name);
        exit(1);
    }

    harness_jit_writable(1);

    if (!g_mem_inited) {
        mem_init();
        g_mem_inited = 1;
    }

    mem_size        = mem_mb * 1024u;
    cpu_f           = (cpu_family_t *) fam;
    cpu             = 0;
    cpu_use_dynarec = 1;
    fpu_softfloat   = harness_softfloat;

    cpu_set();
    g_cpu_opcodes            = x86_opcodes;
    g_cpu_opcodes_0f         = x86_opcodes_0f;
    g_cpu_dynarec_opcodes    = x86_dynarec_opcodes;
    g_cpu_dynarec_opcodes_0f = x86_dynarec_opcodes_0f;
    mem_reset();
    harness_overlay_init();
    mem_a20_key = 2;
    mem_a20_recalc();

    if (!g_codegen_inited) {
        codegen_init();
        g_codegen_inited = 1;
    } else {
        codegen_reset();
    }

    resetx86();
    flushmmucache();
    timer_target = 0x4000000000000000ULL;
}

/* Set by the validation suite for its repeat passes: the code cache is kept
   (no codegen_reset, a soft reset in place of the hard one) so a block run
   once per pass is marked on pass 1, recompiled on pass 2 and run as
   recompiled code from pass 3 on. */
int harness_keep_code_cache = 0;

void
harness_reset_state(void)
{
    harness_overlay_set(0);
    memset(ram, 0, (size_t) mem_size * 1024u);
    if (harness_keep_code_cache) {
        softresetx86();
        x86_was_reset = 0;
    } else {
        codegen_reset();
        resetx86();
    }
    mem_a20_key = 2;
    mem_a20_recalc();
    flushmmucache();
    x86_setopcodes(g_cpu_opcodes, g_cpu_opcodes_0f, g_cpu_dynarec_opcodes, g_cpu_dynarec_opcodes_0f);
    cpu_halted           = 0;
    cpu_state.abrt       = 0;
    cpu_state.flags      = 0x0002;
    cpu_state.eflags     = 0;
    cpu_state.flags_op   = FLAGS_UNKNOWN;
    cpu_state.npxc       = 0x037f;
    cpu_state.npxs       = 0;
    cpu_state.TOP        = 0;
    for (int i = 0; i < 8; i++) {
        cpu_state.ST[i]  = 0.0;
        cpu_state.tag[i] = TAG_EMPTY;
        cpu_state.MM[i].q = 0;
        cpu_state.regs[i].l = 0;
    }
    cpu_state.ismmx      = 0;
    if (fpu_softfloat) {
        /* As FNINIT leaves it, the registers and pointers zeroed; IGNNE#
           deasserted (resetx86 asserts it) */
        memset(&fpu_state, 0, sizeof(fpu_state));
        fpu_state.cwd  = 0x037f;
        fpu_state.tag  = 0xffff;
        x87_sf_written = 0;
        fpu_ignne      = 0;
    }
    tsc                  = 0;
    timer_target         = 0x4000000000000000ULL;
    harness_timer_period = 0;
    pic.int_pending      = 0;
    cpu_events.irq       = 0;
    harness_done         = 0;
    harness_exit_code    = 0;
    harness_io_sink      = 0;
    harness_ferr_count   = 0;
}

static void
load_real_seg(x86seg *s, uint16_t sel)
{
    s->seg        = sel;
    s->base       = (uint32_t) sel << 4;
    s->limit      = 0xffff;
    s->limit_low  = 0;
    s->limit_high = 0xffff;
    s->access     = 0x93;
    s->ar_high    = 0;
    s->checked    = 1;
}

void
harness_setup_real_mode(uint16_t cs_sel, uint16_t ip, uint16_t ds_sel, uint16_t ss_sel, uint16_t sp)
{
    cr0 = cr0 & ~0xe0000001u; /* PE=0, PG=0, CD=0, NW=0 (cache enabled for dynarec) */
    cpu_state.CR0.l = cr0;
    cpu_state.eflags = 0;
    cpu_state.flags  = 0x0002;
    cpu_state.flags_op = FLAGS_UNKNOWN;

    load_real_seg(&cpu_state.seg_cs, cs_sel);
    cpu_state.seg_cs.access = 0x9b;
    load_real_seg(&cpu_state.seg_ds, ds_sel);
    load_real_seg(&cpu_state.seg_es, ds_sel);
    load_real_seg(&cpu_state.seg_fs, ds_sel);
    load_real_seg(&cpu_state.seg_gs, ds_sel);
    load_real_seg(&cpu_state.seg_ss, ss_sel);

    use32         = 0;
    stack32       = 0;
    cpu_state.pc  = ip;
    ESP           = sp;
    cpu_cur_status = CPU_STATUS_NOTFLATDS | CPU_STATUS_NOTFLATSS;
    x86_setopcodes(ops_386, ops_386_0f, dynarec_ops_386, dynarec_ops_386_0f);
    flushmmucache();
    if (!harness_keep_code_cache)
        codegen_reset();
}

void
harness_setup_pm16(uint32_t gdt_base, uint32_t code_base, uint32_t data_base, uint32_t stack_base, uint16_t ip, uint16_t sp)
{
    /* GDT:
     * 0: null
     * 1 (0x08): 16-bit code at code_base, limit 0xffff
     * 2 (0x10): 16-bit data at data_base, limit 0xffff
     * 3 (0x18): 16-bit stack at stack_base, limit 0xffff
     */
    write_gdt_desc(gdt_base, 0, 0, 0, 0, 0);
    write_gdt_desc(gdt_base, 1, code_base, 0xffff, 0x9a, 0x00);
    write_gdt_desc(gdt_base, 2, data_base, 0xffff, 0x92, 0x00);
    write_gdt_desc(gdt_base, 3, stack_base, 0xffff, 0x92, 0x00);

    gdt.base  = gdt_base;
    gdt.limit = 4 * 8 - 1;

    cr0 = (cr0 | 1u) & ~0xe0000000u; /* PE=1, PG=0, CD=0, NW=0 */
    cpu_state.CR0.l = cr0;
    cpu_state.eflags = 0;
    cpu_state.flags  = 0x0002;
    cpu_state.flags_op = FLAGS_UNKNOWN;

    loadcs(0x08);
    loadseg(0x10, &cpu_state.seg_ds);
    loadseg(0x10, &cpu_state.seg_es);
    loadseg(0x10, &cpu_state.seg_fs);
    loadseg(0x10, &cpu_state.seg_gs);
    loadseg(0x18, &cpu_state.seg_ss);

    cpu_state.pc = ip;
    ESP          = sp;
    flushmmucache();
    if (!harness_keep_code_cache)
        codegen_reset();
}

void
harness_set_cr0_bits(uint32_t bits)
{
    cr0 |= bits;
    cpu_state.CR0.l = cr0;
}

void
harness_install_idt_gate32(uint32_t idt_base, int vec, uint16_t sel, uint32_t handler_eip, uint8_t dpl)
{
    uint32_t addr = idt_base + (uint32_t) vec * 8u;
    harness_mem_w16(addr + 0, (uint16_t) (handler_eip & 0xffffu));
    harness_mem_w16(addr + 2, sel);
    harness_mem_w8(addr + 4, 0);
    harness_mem_w8(addr + 5, (uint8_t) (0x8eu | ((dpl & 3u) << 5))); /* Present 32-bit interrupt gate */
    harness_mem_w16(addr + 6, (uint16_t) ((handler_eip >> 16) & 0xffffu));
}

void
harness_setup_pm32(uint32_t gdt_base, uint32_t eip, uint32_t esp, int enable_paging, uint32_t unmapped_page_addr, uint32_t idt_base)
{
    /* GDT:
     * 0 (0x00): null
     * 1 (0x08): 32-bit flat ring-0 code (base 0, limit 4GB)
     * 2 (0x10): 32-bit flat ring-0 data (base 0, limit 4GB)
     * 3 (0x18): 32-bit flat ring-3 code (base 0, limit 4GB)
     * 4 (0x20): 32-bit flat ring-3 data (base 0, limit 4GB)
     * 5 (0x28): reserved for TSS
     * 6 (0x30): 32-bit limited data (base 0x00300000, limit 0x00ff) for #GP limit tests
     */
    write_gdt_desc(gdt_base, 0, 0, 0, 0, 0);
    write_gdt_desc(gdt_base, 1, 0, 0xffffffffu, 0x9a, 0xc0);
    write_gdt_desc(gdt_base, 2, 0, 0xffffffffu, 0x92, 0xc0);
    write_gdt_desc(gdt_base, 3, 0, 0xffffffffu, 0xfa, 0xc0);
    write_gdt_desc(gdt_base, 4, 0, 0xffffffffu, 0xf2, 0xc0);
    write_gdt_desc(gdt_base, 5, 0, 0, 0, 0);
    write_gdt_desc(gdt_base, 6, 0x00300000u, 0x00ffu, 0x92, 0x40);

    gdt.base  = gdt_base;
    gdt.limit = 7 * 8 - 1;

    if (idt_base) {
        idt.base  = idt_base;
        idt.limit = 256 * 8 - 1;
    }

    if (enable_paging) {
        /* Place page directory at 0x00020000 and 4 page tables at 0x00021000..0x00024FFF (16 MB identity mapped) */
        const uint32_t pd_base = 0x00020000u;
        const uint32_t pt_base = 0x00021000u;
        uint32_t       num_mb  = mem_size / 1024u;
        uint32_t       num_pde = (num_mb + 3u) / 4u;
        if (num_pde > 4u)
            num_pde = 4u;

        memset(harness_ram_ptr(pd_base), 0, 4096u * (1u + num_pde));
        for (uint32_t d = 0; d < num_pde; d++) {
            uint32_t pt_phys = pt_base + d * 4096u;
            harness_mem_w32(pd_base + d * 4u, pt_phys | 0x07u); /* P | RW | US */
            for (uint32_t e = 0; e < 1024u; e++) {
                uint32_t phys = (d * 1024u + e) * 4096u;
                if (unmapped_page_addr && phys == (unmapped_page_addr & ~0xfffu)) {
                    harness_mem_w32(pt_phys + e * 4u, 0u); /* Not present */
                } else {
                    harness_mem_w32(pt_phys + e * 4u, phys | 0x07u); /* P | RW | US */
                }
            }
        }
        cr3 = pd_base;
        cr0 = (cr0 & ~0x60000000u) | 0x80000001u; /* PG=1, PE=1, CD=0, NW=0 */
    } else {
        cr3 = 0;
        cr0 = (cr0 | 1u) & ~0xe0000000u; /* PE=1, PG=0, CD=0, NW=0 */
    }

    cpu_state.CR0.l    = cr0;
    cpu_state.eflags   = 0;
    cpu_state.flags    = 0x0002;
    cpu_state.flags_op = FLAGS_UNKNOWN;

    loadcs(0x08);
    loadseg(0x10, &cpu_state.seg_ds);
    loadseg(0x10, &cpu_state.seg_es);
    loadseg(0x10, &cpu_state.seg_fs);
    loadseg(0x10, &cpu_state.seg_gs);
    loadseg(0x10, &cpu_state.seg_ss);

    cpu_state.pc = eip;
    ESP          = esp;
    flushmmucache();
    if (!harness_keep_code_cache)
        codegen_reset();
}

void
harness_setup_v86(uint32_t gdt_base, uint32_t idt_base, uint32_t tss_base,
                  uint32_t ring0_esp, uint32_t gp_handler_eip,
                  uint16_t v86_cs, uint16_t v86_ip, uint16_t v86_ds, uint16_t v86_ss, uint16_t v86_sp)
{
    /* Set up 32-bit PM GDT + IDT first */
    harness_setup_pm32(gdt_base, 0x00100000u, ring0_esp, 0, 0, idt_base);

    /* Configure 32-bit TSS at tss_base (size 104 bytes + IOPB offset past limit) */
    memset(harness_ram_ptr(tss_base), 0, 128);
    harness_mem_w32(tss_base + 4, ring0_esp); /* ESP0 */
    harness_mem_w16(tss_base + 8, 0x10);      /* SS0 */
    harness_mem_w16(tss_base + 102, 104);     /* IO map base */

    /* Install TSS descriptor at GDT selector 0x28 (available 32-bit TSS = 0x89) */
    write_gdt_desc(gdt_base, 5, tss_base, 103, 0x89, 0x00);

    tr.seg        = 0x28;
    tr.base       = tss_base;
    tr.limit      = 103;
    tr.limit_low  = 0;
    tr.limit_high = 103;
    tr.access     = 0x8b; /* busy 32-bit TSS */
    tr.ar_high    = 0;

    /* Install #GP (vector 13) handler to catch V86 sensitive instructions */
    harness_install_idt_gate32(idt_base, 13, 0x08, gp_handler_eip, 0);

    /* Enter V86 mode directly via architectural state (identical to IRET into V86) */
    cpu_state.eflags   = VM_FLAG;       /* VM = 1 */
    cpu_state.flags    = 0x0002;        /* IOPL = 0, IF = 0 */
    cpu_state.flags_op = FLAGS_UNKNOWN;

    load_real_seg(&cpu_state.seg_cs, v86_cs);
    cpu_state.seg_cs.access = 0xf3; /* DPL=3 */
    load_real_seg(&cpu_state.seg_ds, v86_ds);
    cpu_state.seg_ds.access = 0xf3;
    load_real_seg(&cpu_state.seg_es, v86_ds);
    cpu_state.seg_es.access = 0xf3;
    load_real_seg(&cpu_state.seg_fs, v86_ds);
    cpu_state.seg_fs.access = 0xf3;
    load_real_seg(&cpu_state.seg_gs, v86_ds);
    cpu_state.seg_gs.access = 0xf3;
    load_real_seg(&cpu_state.seg_ss, v86_ss);
    cpu_state.seg_ss.access = 0xf3;

    use32         = 0;
    stack32       = 0;
    cpu_state.pc  = v86_ip;
    ESP           = v86_sp;
    cpu_cur_status = CPU_STATUS_V86 | CPU_STATUS_NOTFLATDS | CPU_STATUS_NOTFLATSS;
    x86_setopcodes(ops_386, ops_386_0f, dynarec_ops_386, dynarec_ops_386_0f);
    flushmmucache();
    if (!harness_keep_code_cache)
        codegen_reset();
}

int               harness_remap_thread = 0;
uint32_t          harness_link_epoch   = 0;
static atomic_int remap_run;    /* the guest runs compiled code */
static atomic_int remap_inside; /* a rebuild is under way */

static void *
remap_thread_main(UNUSED(void *priv))
{
    is_cpu_thread = 0;
    while (1) {
        atomic_store(&remap_inside, 1);
        if (atomic_load(&remap_run))
#if defined(CODEGEN_BACKEND_HAS_LINK_SHORT)
            codegen_link_epoch_move();
#else
            ;
#endif
        atomic_store(&remap_inside, 0);
    }
    return NULL;
}

static void
remap_thread_set(int run)
{
    static int started = 0;

    if (!harness_remap_thread)
        return;
    if (!started) {
        pthread_t t;

        started = 1;
        pthread_create(&t, NULL, remap_thread_main, NULL);
    }
    atomic_store(&remap_run, run);
    while (!run && atomic_load(&remap_inside))
        ;
}

uint64_t
harness_run(int use_dynarec, uint64_t max_cycles)
{
    uint64_t start_tsc      = tsc;
    const int32_t slice     = 100000;
    cpu_force_interpreter   = use_dynarec ? 0 : 1;
    cpu_override_dynarec    = 0;
    if (use_dynarec && (cr0 & (1u << 30))) {
        fprintf(stderr, "ERROR: CR0.CD is set; dynarec would be bypassed!\n");
        exit(1);
    }
    harness_done          = 0;
    harness_cycles_left   = 0;
    cpu_halted            = 0;
    timer_target          = harness_timer_period ? (tsc + harness_timer_period) : 0x4000000000000000ULL;
    harness_timer_hash    = 0;

    harness_jit_writable(0);
#if defined(CODEGEN_BACKEND_HAS_LINK_SHORT)
    if (use_dynarec && harness_link_epoch) {
        codegen_link_reset();
        cpu_state.link_epoch = harness_link_epoch;
    }
#endif
    remap_thread_set(use_dynarec);
    while (!harness_done && !cpu_halted && (tsc - start_tsc) < max_cycles) {
        exec386_dynarec(slice);
    }
    remap_thread_set(0);
    harness_jit_writable(1);

    flags_rebuild();
    /* To the exit's OUT where there is one: what the slices run after it
       (the HLT) depends on where it fell in one */
    if (harness_done)
        return harness_exit_tsc - start_tsc;
    return tsc - start_tsc;
}

void
harness_capture_state(guest_state_snapshot_t *out)
{
    flags_rebuild();
    memset(out, 0, sizeof(*out));
    for (int i = 0; i < 8; i++)
        out->regs[i] = cpu_state.regs[i].l;
    out->eip       = cpu_state.pc;
    out->eflags    = ((uint32_t) cpu_state.eflags << 16) | (uint32_t) cpu_state.flags;
    out->npxc      = cpu_state.npxc;
    out->npxs      = (uint16_t) ((cpu_state.npxs & ~0x3800u) | ((uint16_t) (cpu_state.TOP & 7) << 11));
    out->top       = cpu_state.TOP & 7;
    for (int i = 0; i < 8; i++) {
        out->st[i]  = cpu_state.ST[i];
        out->tag[i] = cpu_state.tag[i];
        out->mm[i]  = cpu_state.MM[i].q;
    }
    out->exit_code = harness_exit_code;
    out->halted    = cpu_halted;
    out->done      = harness_done;
    out->sf_cwd    = fpu_state.cwd;
    out->sf_swd    = fpu_state.swd;
    out->sf_tag    = fpu_state.tag;
    out->sf_tos    = fpu_state.tos & 7;
    for (int i = 0; i < 8; i++) {
        out->sf_signif[i]  = fpu_state.st_space[i].signif;
        out->sf_signexp[i] = fpu_state.st_space[i].signExp;
    }
    out->sf_fip = fpu_state.fip;
    out->sf_fdp = fpu_state.fdp;
    out->sf_fcs = fpu_state.fcs;
    out->sf_fds = fpu_state.fds;
    out->sf_foo = fpu_state.foo;
}
