/*
 * Minimal headless stubs for linking 86Box's production cpu, dynarec, cgt,
 * softfloat3e, and mem objects without GUI/device/audio subsystems.
 */
#define _GNU_SOURCE
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <pthread.h>

#include <86box/86box.h>
#include <86box/plat.h>
#include <86box/plat_unused.h>
#include <86box/thread.h>
#include <86box/timer.h>
#include <86box/io.h>
#include <86box/mem.h>
#include <86box/nmi.h>
#include <86box/pic.h>
#include <86box/machine.h>
#include <86box/device.h>
#include <86box/chipset.h>
#include <86box/agpgart.h>
#include <86box/automation.h>
#include <86box/debugger.h>
#include <86box/i8018x.h>
#include <86box/ini.h>
#include "cpu.h"
#include "codegen.h"
#include "codegen_backend.h"
#ifdef CODEGEN_BACKEND_HAS_BLOCK_LINK
#    include "codegen_link.h"
#endif
#include "x86_interrupt.h"
#include "../lapic_policy.h"

/* Harness exit hook triggered by guest OUT 0xF0, AL */
volatile int      harness_done        = 0;
volatile uint8_t  harness_exit_code   = 0;
volatile uint32_t harness_io_sink     = 0;
volatile uint64_t harness_exit_tsc    = 0;
volatile int32_t  harness_cycles_left = 0;

/* Core emulator globals referenced by cpu / mem / codegen */
int      machine         = 0;
int      cpu             = 0;
int      cpu_use_dynarec = 1;
int      fpu_type        = FPU_INTERNAL;
int      fpu_softfloat   = 0; /* harness_init_machine sets it (--softfloat) */
uint32_t mem_size        = 16384; /* 16 MB in KB */
double   cpuclock        = 200000000.0;
uint64_t TIMER_USEC      = 200;
uint64_t timer_target    = 0x4000000000000000ULL;

int      is_pcjr            = 0;
int      inboard386_present = 0;
void     pcjr_waitstates(UNUSED(void *priv)) {}
int      force_10ms         = 0;
int      dump_missing       = 0;
int      agp_burst_time     = 1;
int      agp_nonburst_time  = 1;
int      pci_burst_time     = 1;
int      pci_nonburst_time  = 1;

int      nmi_mask          = 0;
int    (*nmi_line_level)(void) = NULL;
pic_t    pic;
pic_t    pic2;
int      cascade = 0;

uint8_t  ioapic_irq_path_active = 0;
__thread int is_cpu_thread      = 1;
int      io_delay               = 0;
int      io_delay_multi         = 0;
uint8_t  io_turbo_map[65536];
int      io_turbo_throttle      = 0;

struct i8018x_pcb_t *i8018x_pcb_current = NULL;

/* Minimal dummy machine table for cpu_set() */
static int
dummy_machine_init(UNUSED(const machine_t *model))
{
    return 1;
}

const machine_t machines[] = {
    {
        .name          = "Headless Dynarec Harness",
        .internal_name = "dynarec_harness",
        .bus_flags     = MACHINE_PCI,
        .flags         = MACHINE_AT | MACHINE_PCI,
        .init          = dummy_machine_init,
    },
    { .name = NULL }
};

int
machine_ibmxt_inboard386_init(UNUSED(const machine_t *model))
{
    return 0;
}
int machine_at_cobalt3k_init(UNUSED(const machine_t *model)) { return 0; }
int machine_at_nupro592_init(UNUSED(const machine_t *model)) { return 0; }
int machine_at_tandy_vis_init(UNUSED(const machine_t *model)) { return 0; }
int machine_pc9801bx4_init(UNUSED(const machine_t *model)) { return 0; }
int machine_pc9801da_init(UNUSED(const machine_t *model)) { return 0; }
int machine_pc9801vx_init(UNUSED(const machine_t *model)) { return 0; }
int machine_pc9821xe10_init(UNUSED(const machine_t *model)) { return 0; }
int machine_xt_ibm5535_init(UNUSED(const machine_t *model)) { return 0; }
int machine_xt_ibm5550_init(UNUSED(const machine_t *model)) { return 0; }
int machine_xt_ibm5550m_init(UNUSED(const machine_t *model)) { return 0; }
int machine_xt_ec1834_init(UNUSED(const machine_t *model)) { return 0; }
int machine_pc9821an_init(UNUSED(const machine_t *model)) { return 0; }
uint32_t machine_pc98_cpu_board_speed(UNUSED(int m), UNUSED(const char *family), UNUSED(uint32_t rspeed), UNUSED(double multi)) { return 0; }

int
machine_has_bus(UNUSED(int m), uintptr_t bus_flags)
{
    return (machines[0].bus_flags & bus_flags) != 0;
}

int
machine_has_flags(UNUSED(int m), uintptr_t flags)
{
    return (machines[0].flags & flags) != 0;
}

const char *
machine_get_internal_name(void)
{
    return machines[0].internal_name;
}

const device_t *
machine_get_device(UNUSED(int m))
{
    return NULL;
}

/* Logging and fatal */
void
pclog(const char *fmt, ...)
{
    (void) fmt;
}

void
fatal(const char *fmt, ...)
{
    va_list ap;
    fprintf(stderr, "FATAL: ");
    va_start(ap, fmt);
    vfprintf(stderr, fmt, ap);
    va_end(ap);
    fflush(stderr);
    abort();
}

/* Platform mmap/munmap for JIT executable code cache */
void *
plat_mmap(size_t size, uint8_t executable, uint8_t *large)
{
    if (large)
        *large = 0;
    int prot = PROT_READ | PROT_WRITE | (executable ? PROT_EXEC : 0);
    int flags = MAP_PRIVATE | MAP_ANONYMOUS;
#if defined(__APPLE__) && defined(MAP_JIT)
    /* Apple Silicon refuses RWX pages without MAP_JIT (as the SDL/Qt plat_mmap do) */
    if (executable)
        flags |= MAP_JIT;
#endif
    void *p  = mmap(NULL, size, prot, flags, -1, 0);
    if (p == MAP_FAILED)
        return NULL;
    return p;
}

void
plat_munmap(void *ptr, size_t size)
{
    if (ptr)
        munmap(ptr, size);
}

/* Threading / mutex stubs */
mutex_t *
thread_create_mutex(void)
{
    pthread_mutex_t *m = calloc(1, sizeof(pthread_mutex_t));
    if (m)
        pthread_mutex_init(m, NULL);
    return (mutex_t *) m;
}

int
thread_wait_mutex(mutex_t *mutex)
{
    if (mutex)
        pthread_mutex_lock((pthread_mutex_t *) mutex);
    return 1;
}

int
thread_release_mutex(mutex_t *mutex)
{
    if (mutex)
        pthread_mutex_unlock((pthread_mutex_t *) mutex);
    return 1;
}

/* Blit & speed stubs */
void startblit(void) {}
void endblit(void) {}
void pc_speed_changed(void) {}
int  video_get_wait_states(void) { return 0; }

/* Timer stubs */
void timer_add(pc_timer_t *timer, void (*callback)(void *priv), void *priv, int start_timer)
{
    if (timer) {
        memset(timer, 0, sizeof(*timer));
        timer->callback = callback;
        timer->priv     = priv;
        timer->flags    = start_timer ? TIMER_ENABLED : 0;
    }
}
void timer_enable(pc_timer_t *timer) { if (timer) timer->flags |= TIMER_ENABLED; }
void timer_disable(pc_timer_t *timer) { if (timer) timer->flags &= ~TIMER_ENABLED; }
void timer_stop(pc_timer_t *timer) { if (timer) timer->flags &= ~TIMER_ENABLED; }
void timer_on_auto(UNUSED(pc_timer_t *timer), UNUSED(double period)) {}
/* With harness_timer_period set (by a case's setup; harness_reset_state()
   clears it), a periodic timer that raises an interrupt, vector 0x20, on
   every run. harness_timer_hash folds in the TSC of each run, so a run at
   another TSC shows. */
uint64_t harness_timer_period = 0;
uint64_t harness_timer_hash   = 0;

void
timer_process(void)
{
    if (!harness_timer_period) {
        timer_target = 0x4000000000000000ULL;
        return;
    }
    while (TIMER_VAL_LESS_THAN_VAL(timer_target, tsc)) {
        harness_timer_hash = (harness_timer_hash ^ tsc) * 1099511628211ull;
        timer_target += harness_timer_period;
        pic.int_pending = 1;
        __atomic_store_n(&cpu_events.irq, 1, __ATOMIC_RELEASE);
    }
}
void
timer_set_new_tsc(uint64_t new_tsc)
{
    if (cpu_use_dynarec) {
        update_tsc();
        update_tsc_write(new_tsc);
    }
    timer_target = new_tsc + (timer_target - tsc);
    tsc          = new_tsc;
}

/* I/O stubs with port 0xF0 exit hook */
uint8_t
inb(uint16_t port)
{
    /* A PIT counter read brings the TSC up to date first, as pit_fast.c
       does */
    if ((port == 0x40) && cpu_use_dynarec)
        update_tsc();
    return 0xff;
}

uint16_t
inw(UNUSED(uint16_t port))
{
    return 0xffff;
}

uint32_t
inl(UNUSED(uint16_t port))
{
    return 0xffffffffu;
}

/* A device mapping over the page at 400000h that reads as the page after it
   and has nothing to run code from, for the link cases */
static mem_mapping_t overlay_mapping;

static uint8_t
overlay_readb(uint32_t addr, UNUSED(void *priv))
{
    return ram[addr + 0x1000];
}

static uint16_t
overlay_readw(uint32_t addr, UNUSED(void *priv))
{
    return *(uint16_t *) &ram[addr + 0x1000];
}

static uint32_t
overlay_readl(uint32_t addr, UNUSED(void *priv))
{
    return *(uint32_t *) &ram[addr + 0x1000];
}

/* A device register at 600000h whose read brings the TSC up to date */
static mem_mapping_t register_mapping;

static uint32_t
register_readl(UNUSED(uint32_t addr), UNUSED(void *priv))
{
    if (cpu_use_dynarec)
        update_tsc();
    return 0x12345678;
}

void
harness_overlay_init(void)
{
    memset(&register_mapping, 0, sizeof(register_mapping));
    mem_mapping_add(&register_mapping, 0x600000, 0x1000, NULL, NULL, register_readl,
                    NULL, NULL, NULL, NULL, MEM_MAPPING_INTERNAL, NULL);
    memset(&overlay_mapping, 0, sizeof(overlay_mapping));
    mem_mapping_add(&overlay_mapping, 0x400000, 0x1000, overlay_readb, overlay_readw, overlay_readl,
                    NULL, NULL, NULL, &ram[0x401000], MEM_MAPPING_INTERNAL | MEM_MAPPING_NO_CODEGEN, NULL);
    mem_mapping_disable(&overlay_mapping);
}

void
harness_overlay_set(int on)
{
    if (on)
        mem_mapping_enable(&overlay_mapping);
    else
        mem_mapping_disable(&overlay_mapping);
}

static void *
overlay_thread(void *priv)
{
    is_cpu_thread = 0;
    harness_overlay_set((int) (intptr_t) priv);
    return NULL;
}

static void *
irq_thread(UNUSED(void *priv))
{
    is_cpu_thread   = 0;
    pic.int_pending = 1;
    __atomic_store_n(&cpu_events.irq, 1, __ATOMIC_RELEASE);
    return NULL;
}

void
outb(uint16_t port, uint8_t val)
{
    if (port == 0xF0) {
        /* The time of the OUT: the C loop's last tsc sync, and the cycles
           run since (the link routine moves both on as it links) */
        harness_exit_tsc    = cpu_state.tsc_end - (int64_t) cycles;
        harness_exit_code   = val;
        harness_cycles_left = cycles;
        harness_done        = 1;
        cycles              = 0;
    } else if (port == 0xF1) {
        harness_io_sink = val;
    } else if (port == 0xE2) {
        mem_a20_key = val ? 2 : 0;
        mem_a20_recalc();
    } else if (port == 0xE3) {
        harness_overlay_set(val);
    } else if (port == 0xE4) {
        mem_writeb_phys(0x400002, val);
    } else if (port == 0xE8) {
        mem_writeb_phys(0x400001, val);
    } else if (port == 0xE5) {
        ram[0x400002] = val;
        mem_invalidate_range(0x400000, 0x400fff);
    } else if (port == 0xE9) {
        mem_set_page_byte_masks(&pages[0x400], val ? 0x401 : 0x400);
    } else if (port == 0xE6) {
        pthread_t t;

        pthread_create(&t, NULL, overlay_thread, (void *) (intptr_t) val);
        pthread_join(t, NULL);
    } else if (port == 0xEA) {
        pthread_t t;

        pthread_create(&t, NULL, irq_thread, NULL);
        pthread_detach(t);
    } else if (port == 0xE7) {
#if defined(CODEGEN_BACKEND_HAS_LINK_SHORT)
        cpu_state.link_epoch = 0xffffffff;
        codegen_link_epoch_move();
#endif
    }
}

void
outw(UNUSED(uint16_t port), uint16_t val)
{
    harness_io_sink = val;
}

void
outl(uint16_t port, uint32_t val)
{
    if (port == 0xF4) {
        harness_io_sink = val;
    }
}

void io_handler(UNUSED(uint8_t set), UNUSED(uint16_t base), UNUSED(uint16_t size),
                UNUSED(uint8_t (*inb_fn)(uint16_t addr, void *priv)),
                UNUSED(uint16_t (*inw_fn)(uint16_t addr, void *priv)),
                UNUSED(uint32_t (*inl_fn)(uint16_t addr, void *priv)),
                UNUSED(void (*outb_fn)(uint16_t addr, uint8_t val, void *priv)),
                UNUSED(void (*outw_fn)(uint16_t addr, uint16_t val, void *priv)),
                UNUSED(void (*outl_fn)(uint16_t addr, uint32_t val, void *priv)),
                UNUSED(void *priv)) {}

/* PIC / DMA / PCI / Device reset stubs */
int     cascade;
int     i8018x_pcb_cascade; /*pic_any_pending() is inline in pic.h*/

int
picinterrupt(void)
{
    if (!pic.int_pending)
        return -1;
    pic.int_pending = 0;
    return 0x20;
}
uint8_t pic_irq_ack(void) { return 0xff; }
uint8_t pic_irq_ack_instance(UNUSED(pic_t *dev)) { return 0xff; }
/* IRQ 13 (FERR# with CR0.NE clear, x87_ferr_assert) counted into the guest
   dword at harness_ferr_count (0: not counted), where the guest reads it;
   nothing is delivered */
uint32_t harness_ferr_count = 0;
extern uint32_t harness_mem_r32(uint32_t phys);
extern void     harness_mem_w32(uint32_t phys, uint32_t v);
void
picint_common(uint16_t num, UNUSED(int level), int set, UNUSED(uint8_t *irq_state))
{
    if (set && (num & (1 << 13)) && harness_ferr_count)
        harness_mem_w32(harness_ferr_count, harness_mem_r32(harness_ferr_count) + 1);
}
void dma_reset(void) {}
void dma_set_at(UNUSED(int at)) {}
void pci_reset(void) {}
void ppi_reset(void) {}
void device_reset_all(UNUSED(uint32_t match_flags)) {}
void spd_write_drbs(UNUSED(uint8_t *regs), UNUSED(uint8_t reg_min), UNUSED(uint8_t reg_max), UNUSED(int variant)) {}

/* AGP GART stubs */
int
agpgart_is_aperture(UNUSED(const mem_mapping_t *map))
{
    return 0;
}

const uint32_t *
agpgart_cpu_entry(UNUSED(const mem_mapping_t *map), UNUSED(uint32_t addr),
                  UNUSED(_Atomic uint32_t **gen), UNUSED(uint32_t *val), UNUSED(uint32_t *ra))
{
    return NULL;
}

/* Automation / Debugger / Config / i8018x stubs */
#ifdef USE_AUTOMATION
int     automation_int_on      = 0;
int     automation_int_pending = 0;
uint8_t automation_int_traced[256];
void    automation_reset(UNUSED(int hard)) {}
void    automation_int_check(void) {}
void    automation_int_enter(UNUSED(int vector)) {}
void    automation_int_fault(void) {}
#endif
int  debugger_instruction(UNUSED(int partial)) { return 0; }
int  i8018x_pcb_icu_pending(void) { return 0; }
int  i8018x_pcb_icu_take(UNUSED(int *type)) { return -1; }
ini_t config_get_ini(void) { return NULL; }
ini_section_t ini_find_section(UNUSED(ini_t ini), UNUSED(const char *name)) { return NULL; }
int ini_section_get_int(UNUSED(ini_section_t section), UNUSED(const char *name), int def) { return def; }

/* APIC / LAPIC / IOAPIC stubs */
int      apic_cpu_feature_enabled_for_model(UNUSED(int model_capable)) { return 0; }
void     lapic_set_index_source(UNUSED(lapic_index_source_t source)) {}
void     lapic_id_sync_index(UNUSED(uint8_t lapic_index), UNUSED(uint8_t id)) {}
void     lapic_apic_base_msr_sync_index(UNUSED(uint8_t lapic_index), UNUSED(uint64_t val)) {}
void     lapic_svr_sync_index(UNUSED(uint8_t lapic_index), UNUSED(uint32_t svr)) {}
void     lapic_tpr_sync_index(UNUSED(uint8_t lapic_index), UNUSED(uint32_t tpr)) {}
void     lapic_ldr_sync_index(UNUSED(uint8_t lapic_index), UNUSED(uint32_t ldr)) {}
void     lapic_dfr_sync_index(UNUSED(uint8_t lapic_index), UNUSED(uint32_t dfr)) {}
void     lapic_version_sync_index(UNUSED(uint8_t lapic_index), UNUSED(uint32_t version)) {}
void     lapic_arb_id_sync_index(UNUSED(uint8_t lapic_index), UNUSED(uint32_t apr)) {}
void     lapic_ppr_sync_index(UNUSED(uint8_t lapic_index), UNUSED(uint32_t ppr)) {}
void     lapic_esr_sync_index(UNUSED(uint8_t lapic_index), UNUSED(uint32_t esr)) {}
void     lapic_icr_lo_sync_index(UNUSED(uint8_t lapic_index), UNUSED(uint32_t icr_lo)) {}
void     lapic_icr_hi_sync_index(UNUSED(uint8_t lapic_index), UNUSED(uint32_t icr_hi)) {}
void     lapic_rrr_sync_index(UNUSED(uint8_t lapic_index), UNUSED(uint32_t rrr)) {}
void     lapic_lvt_timer_sync_index(UNUSED(uint8_t lapic_index), UNUSED(uint32_t lvt)) {}
void     lapic_lvt_thermal_sync_index(UNUSED(uint8_t lapic_index), UNUSED(uint32_t lvt)) {}
void     lapic_lvt_perf_sync_index(UNUSED(uint8_t lapic_index), UNUSED(uint32_t lvt)) {}
void     lapic_lvt_lint0_sync_index(UNUSED(uint8_t lapic_index), UNUSED(uint32_t lvt)) {}
void     lapic_lvt_lint1_sync_index(UNUSED(uint8_t lapic_index), UNUSED(uint32_t lvt)) {}
void     lapic_lvt_error_sync_index(UNUSED(uint8_t lapic_index), UNUSED(uint32_t lvt)) {}
void     lapic_timer_initial_sync_index(UNUSED(uint8_t lapic_index), UNUSED(uint32_t initial)) {}
void     lapic_timer_divide_cfg_sync_index(UNUSED(uint8_t lapic_index), UNUSED(uint32_t divide_cfg)) {}
void     lapic_lint1_redeliver_index(UNUSED(uint8_t index)) {}
void     lapic_index_board_reset(UNUSED(uint8_t lapic_index)) {}
int      ioapic_external_interrupt_pending(void) { return 0; }
int      ioapic_external_interrupt_vector(void) { return -1; }
int      ioapic_pic_fallback_allowed(void) { return 1; }
int      ioapic_lint1_raise(void) { return 0; }
void     ioapic_processor_reset(void) {}
int      lapic_vector_valid(uint8_t vector) { return vector >= 16; }
int      lapic_priority_deliverable(UNUSED(uint8_t vector), UNUSED(uint32_t ppr)) { return 0; }
uint32_t lapic_processor_priority(uint32_t tpr, UNUSED(int isr_vector), UNUSED(int p6)) { return tpr; }
uint32_t lapic_tpr_sanitize(uint32_t val) { return val & 0xff; }
uint32_t lapic_ldr_sanitize(uint32_t val) { return val; }
uint32_t lapic_dfr_sanitize(uint32_t val) { return val; }
uint32_t lapic_divide_cfg_sanitize(uint32_t val) { return val; }
uint32_t lapic_svr_sanitize(uint32_t val) { return val; }
uint32_t lapic_esr_sanitize(uint32_t val) { return val; }
uint32_t lapic_icr_lo_load_sanitize(uint32_t val) { return val; }
uint32_t lapic_icr_hi_sanitize(uint32_t val) { return val; }
uint32_t lapic_lvt_sanitize(UNUSED(uint32_t reg), uint32_t val) { return val; }
int      lapic_mmio_reg_read_only(UNUSED(uint32_t reg)) { return 0; }
uint32_t lapic_timer_current_from_state(uint32_t active_count, UNUSED(uint64_t start_tsc),
                                        UNUSED(uint64_t now_tsc), UNUSED(double clocks_per_count)) { return active_count; }
void     lapic_timer_rebase_state(UNUSED(uint32_t initial), UNUSED(uint32_t current),
                                  UNUSED(uint64_t now_tsc), UNUSED(uint32_t *active_count),
                                  UNUSED(uint64_t *start_tsc), UNUSED(uint8_t *enabled)) {}
uint32_t lapic_timer_restore_state(UNUSED(uint32_t initial), uint32_t current,
                                   UNUSED(int restore_enabled), UNUSED(uint64_t now_tsc),
                                   UNUSED(uint32_t *active_count), UNUSED(uint64_t *start_tsc),
                                   UNUSED(uint8_t *enabled)) { return current; }
uint32_t lapic_timer_periodic_restart_state(uint32_t initial, UNUSED(uint64_t now_tsc),
                                            UNUSED(uint32_t *active_count), UNUSED(uint64_t *start_tsc)) { return initial; }

/* rom.c is not linked; mem.c may compare a mapping's handler with it. */
uint8_t
rom_read(UNUSED(uint32_t addr), UNUSED(void *priv))
{
    return 0xff;
}
