/* render-library.c: the Voodoo triangle renderer of one 86Box tree as a library of its own, with stubs for the rest of 86Box.
   build.sh sets SRC_RENDER to the tree's vid_voodoo_render.c and builds it as
     lib-<name>.so        as 86Box calls it, for times
     lib-<name>-check.so  CHECK_REGISTERS: every call of the generated code goes through registers.h
     lib-<name>-win.so    CHECK_REGISTERS and CHECK_WINDOWS (x86-64 only): the same with the Windows calling convention */
#define HAVE_STDARG_H
#include <stdarg.h>
#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include <stdlib.h>
#include <stddef.h>
#include <wchar.h>
#include <math.h>
#include <sys/mman.h>
#ifdef __APPLE__
#    include <pthread.h>
#endif
#include <86box/86box.h>
#include "cpu.h"
#include <86box/machine.h>
#include <86box/device.h>
#include <86box/mem.h>
#include <86box/timer.h>
#include <86box/plat.h>
#include <86box/thread.h>
#include <86box/video.h>
#include <86box/vid_svga.h>
#include <86box/vid_voodoo_common.h>
#include <86box/vid_voodoo_dither.h>
#include <86box/vid_voodoo_regs.h>
#include <86box/vid_voodoo_render.h>
#include <86box/vid_voodoo_texture.h>

#define EXPORT __attribute__((visibility("default")))

#ifdef CHECK_REGISTERS
#    include "registers.h"
/* Only the call in voodoo_half_triangle() has a parenthesis right behind the name, so only the call is replaced. */
#    define voodoo_draw(state, params, x, real_y) checked_call((void *) voodoo_draw, state, params, x, real_y)
#endif
#ifdef CHECK_WINDOWS
/* All headers are read already: only the code generator sees this. */
#    include <xmmintrin.h>
#    define _WIN64 1
#endif
#include SRC_RENDER
#undef voodoo_draw

rgba8_t rgb565[0x10000];
int     tris;

void
fatal(const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    vfprintf(stderr, fmt, ap);
    va_end(ap);
    abort();
}

void *
plat_mmap(size_t size, uint8_t executable, uint8_t *low)
{
    int   prot = PROT_READ | PROT_WRITE | (executable ? PROT_EXEC : 0);
    int   flags = MAP_PRIVATE;
    void *p;

    (void) low;
#ifdef __APPLE__
    p = mmap(NULL, size, prot, flags | MAP_ANON | (executable ? MAP_JIT : 0), -1, 0);
    if (executable)
        pthread_jit_write_protect_np(0);
#else
    p = mmap(NULL, size, prot, flags | MAP_ANONYMOUS, -1, 0);
#endif
    if (p == MAP_FAILED)
        fatal("mmap failed\n");
    return p;
}

void     plat_munmap(void *p, size_t size) { munmap(p, size); }
uint64_t plat_timer_read(void) { return 0; }
void     thread_set_event(event_t *e) { (void) e; }
void     thread_reset_event(event_t *e) { (void) e; }
int      thread_wait_event(event_t *e, int timeout) { (void) e; (void) timeout; return 0; }
void     voodoo_use_texture(voodoo_t *v, voodoo_params_t *p, int tmu) { (void) v; (void) p; (void) tmu; }

EXPORT void
lib_init(voodoo_t *v)
{
    for (int c = 0; c < 0x10000; c++) {
        int r = (c >> 8) & 0xf8, g = (c >> 3) & 0xfc, b = (c << 3) & 0xf8;

        rgb565[c].r = r | (r >> 5);
        rgb565[c].g = g | (g >> 6);
        rgb565[c].b = b | (b >> 5);
        rgb565[c].a = 0xff;
    }
    voodoo_lod_table_init();
    voodoo_codegen_init(v);
}

EXPORT void
lib_triangle(voodoo_t *v, voodoo_params_t *p, int thread)
{
    voodoo_triangle(v, p, thread);
}

EXPORT size_t
lib_size(int what)
{
    return what == 0 ? sizeof(voodoo_t) : what == 1 ? sizeof(voodoo_params_t) : BLOCK_SIZE;
}

/* The generated code for these parameters. */
EXPORT void *
lib_code(voodoo_t *v, voodoo_params_t *p, int thread)
{
    voodoo_state_t s;

    memset(&s, 0, sizeof s);
    s.xdir = p->sign ? -1 : 1;
    for (int t = 0; t < 2; t++) {
        s.clamp_s[t] = p->textureMode[t] & TEXTUREMODE_TCLAMPS;
        s.clamp_t[t] = p->textureMode[t] & TEXTUREMODE_TCLAMPT;
    }
    return voodoo_get_block(v, p, &s, thread);
}

/* Calls of the generated code, and registers it did not give back; -1: not a checking library. */
EXPORT long
lib_calls(void)
{
#ifdef CHECK_REGISTERS
    return checked_calls;
#else
    return -1;
#endif
}

EXPORT long
lib_registers_lost(void)
{
#ifdef CHECK_REGISTERS
    return checked_lost;
#else
    return 0;
#endif
}

EXPORT void
lib_seed(uint64_t seed)
{
#ifdef CHECK_REGISTERS
    checked_random = seed | 1;
#else
    (void) seed;
#endif
}
