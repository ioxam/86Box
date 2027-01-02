/* A price for the cache misses of the Pentium MMX: trial only (exp/h10-trial),
   never to be sent. The rules are those of scratch/h10/exact/h10.h, way "A":
   16 KB of data and 16 KB of code, 128 sets of 4 lines, first in first out;
   512 KB behind them, direct mapped; 64 and 32 page entries. All times here
   are in half clocks. */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <86box/86box.h>
#include "cpu.h"
#include <86box/mem.h>
#include <86box/plat_unused.h>
#include "x86.h"
#include "x86seg_common.h"
#include "x86seg.h"
#define CM_COUNT
#define CM_PLAIN
#include "386_common.h"

#define CM_LINES (1u << 24) /* 512 MB of RAM */
#define L2_LINES 16384

int cpu_cache_miss = 0;
int cm_on          = 0;
int cm_log         = 0;
int cm_plant       = 0;
int cm_ready       = 0;

uint8_t        cm_line[CM_LINES];
static uint8_t cm_empty[CM_LINES]; /* what the stores read behind a store that missed */

uint32_t cm_block_line[CM_CODE_LINES];
int      cm_block_lines;

static uint32_t tag[2][128][4]; /* 0 data, 1 code; the line + 1 */
static uint32_t filled[2][128][4];
static uint32_t fills;
static uint32_t l2[L2_LINES];
static uint32_t page[2][64];
static uint64_t used[2][64];
static uint8_t  page_at[2][CM_LINES >> 7]; /* where a page is in page[], + 1 */
static uint64_t ticks;
static int64_t  bus;
static int64_t  wdone;
static int64_t  slot[5];
static int      buf;
static int      armed;
static uint32_t last_page;
static int      half; /* a half clock not yet taken off cycles */
static uint32_t at_line;

enum { N_RMISS, N_WMISS, N_CMISS, N_RSLOW, N_WSLOW, N_CSLOW, N_DTLB, N_ITLB, N_L2MISS, N_CHANGED, N_ARMED, N_CREAD, N_CWRITE, N_DEVICE, N_WAIT, COUNTS };
static const char *const count_name[COUNTS] = { "rmiss", "wmiss", "cmiss", "rslow", "wslow", "cslow", "dtlb", "itlb", "l2miss", "changed", "armed", "cread", "cwrite", "device", "wait" };
static uint64_t          count[COUNTS];

#define COUNT(what, n)          \
    do {                        \
        if (cm_log)             \
            count[what] += (n); \
    } while (0)

static void
arm(int on)
{
    armed           = on;
    cpu_state.cm_wr = (uintptr_t) (on ? cm_empty : cm_line) - ((uintptr_t) ram >> 5);
}

void
cm_settings(void)
{
    if (getenv("BX_CM"))
        cpu_cache_miss = atoi(getenv("BX_CM"));
    if (getenv("BX_CM_PLANT"))
        cm_plant = atoi(getenv("BX_CM_PLANT"));
    cm_log = !!getenv("BX_CM_LOG");
}

static inline void
forget_pages(void)
{
    for (int k = 0; k < 2; k++) {
        for (int i = 0; i < 64; i++) {
            if (page[k][i])
                page_at[k][page[k][i] - 1] = 0;
        }
    }
    memset(page, 0, sizeof(page));
    memset(used, 0, sizeof(used));
}

void
cm_setup(void)
{
    cm_on = 0;
#if (defined(__aarch64__) || defined(__x86_64__)) && !defined(_WIN32)
    cm_on = cpu_cache_miss && cm_ready && ram && cpu_s && (cpu_s->cpu_type == CPU_PENTIUMMMX) && (((uint64_t) mem_size << 10) <= ((uint64_t) CM_LINES << 5));
#endif
    if (!cm_on)
        return;
    memset(cm_line, 0, ((size_t) mem_size << 10) >> 5);
    memset(tag, 0, sizeof(tag));
    memset(filled, 0, sizeof(filled));
    memset(l2, 0, sizeof(l2));
    forget_pages();
    bus = wdone = INT64_MIN / 4;
    for (int c = 0; c < 5; c++)
        slot[c] = INT64_MIN / 4;
    buf = half = 0;
    last_page = at_line = ~0u;
    cpu_state.cm_rd     = (uintptr_t) cm_line - ((uintptr_t) ram >> 5);
    cpu_state.cm_owed   = 0;
    arm(0);
}

static inline int64_t
clock_at(int32_t left, int owed)
{
    return 2 * ((int64_t) cpu_state.tsc_end - left + owed) + half;
}

static inline void
charge(int64_t from, int64_t to)
{
    const int64_t w = (to - from) + half;

    COUNT(N_WAIT, to - from);
    cycles -= (int) (w >> 1);
    half = w & 1;
}

/* No wait is that long: the counter was written meanwhile */
static inline void
until(int64_t *now, int64_t t)
{
    if ((t > *now) && (t < (*now + 20000)))
        *now = t;
}

static inline int
where(int k, uint32_t l)
{
    const uint32_t *t = tag[k][l & 127];

    for (int w = 0; w < 4; w++) {
        if (t[w] == l + 1)
            return w;
    }
    return -1;
}

/* The page used longest ago goes. Only a page that is not there is looked for
   in all entries */
static inline int
tlb(int k, uint32_t p)
{
    const int n   = k ? 32 : 64;
    int       old = page_at[k][p];

    if (old) {
        used[k][old - 1] = ++ticks;
        return 0;
    }
    for (int i = 1; i < n; i++) {
        if (used[k][i] < used[k][old])
            old = i;
    }
    if (page[k][old])
        page_at[k][page[k][old] - 1] = 0;
    page_at[k][p] = old + 1;
    page[k][old]  = p + 1;
    used[k][old]  = ++ticks;
    return 1;
}

static inline int
second(uint32_t l, int bring)
{
    uint32_t *p = &l2[l & (L2_LINES - 1)];

    if (*p == l + 1)
        return 1;
    if (bring)
        *p = l + 1;
    return 0;
}

static inline void
out(int k, uint32_t l)
{
    int w;

    if (!(cm_line[l] & (k ? CM_CODE : CM_DATA)))
        return;
    w = where(k, l);
    if (w >= 0) {
        tag[k][l & 127][w] = 0;
        cm_line[l] &= k ? ~CM_CODE : ~(CM_DATA | CM_CHANGED);
    }
}

/* 1: a changed line went for it */
static int
fetch_line(int k, uint32_t l)
{
    uint32_t *t   = tag[k][l & 127];
    uint32_t *q   = filled[k][l & 127];
    int       was = 0;
    int       w;

    for (w = 0; (w < 4) && t[w]; w++)
        ;
    if (w == 4) {
        uint32_t v;

        w = 0;
        for (int i = 1; i < 4; i++) {
            if (q[i] < q[w])
                w = i;
        }
        if (cm_plant == 2)
            w = (w + 1) & 3;
        v   = t[w] - 1;
        was = !k && (cm_line[v] & CM_CHANGED);
        cm_line[v] &= k ? ~CM_CODE : ~(CM_DATA | CM_CHANGED);
    }
    t[w] = l + 1;
    q[w] = ++fills;
    cm_line[l] |= k ? CM_CODE : CM_DATA;
    return was;
}

static void
slow_read(uint32_t p, int64_t from)
{
    const uint32_t l   = p >> 5;
    int64_t        now = from;
    int            mem;

    if (cr0 & (1 << 30))
        return;
    COUNT(N_RSLOW, 1);
    if ((cr0 >> 31) && tlb(0, p >> 12)) {
        COUNT(N_DTLB, 1);
        now += 64;
    }
    if (cm_line[l] & CM_DATA) {
        charge(from, now);
        return;
    }
    COUNT(N_RMISS, 1);
    until(&now, bus);
    mem = !second(l, 1);
    if (mem) {
        COUNT(N_L2MISS, 1);
        now += ((p >> 12) == last_page) ? 61 : 95;
        last_page = p >> 12;
    } else
        now += (cm_plant == 1) ? 24 : 33;
    bus = now;
    if (fetch_line(0, l)) {
        COUNT(N_CHANGED, 1);
        bus = now + (mem ? 100 : 70);
    }
    out(1, l);
    charge(from, now);
}

static void
slow_write(uint32_t p, int64_t from)
{
    const uint32_t l   = p >> 5;
    int64_t        now = from;
    int64_t        start;

    if (cr0 & (1 << 30))
        return;
    COUNT(N_WSLOW, 1);
    if ((cr0 >> 31) && tlb(0, p >> 12)) {
        COUNT(N_DTLB, 1);
        now += 64;
    }
    if (cm_line[l] & CM_DATA) {
        cm_line[l] |= CM_CHANGED;
        if (armed) {
            COUNT(N_ARMED, 1);
            arm(0);
        }
        until(&now, wdone);
        charge(from, now);
        return;
    }
    COUNT(N_WMISS, 1);
    arm(1);
    out(1, l);
    until(&now, slot[buf]);
    start     = (bus > now) && (bus < (now + 20000)) ? bus : now;
    bus       = start + 21;
    slot[buf] = wdone = start + 30;
    buf               = (buf + 1) % 5;
    if (!second(l, 0))
        last_page = ~0u;
    charge(from, now);
}

static void
slow_code(uint32_t l)
{
    const int64_t from = clock_at(cycles, 0);
    int64_t       now  = from;
    int           mem;

    if (cr0 & (1 << 30))
        return;
    COUNT(N_CSLOW, 1);
    if ((cr0 >> 31) && tlb(1, l >> 7)) {
        COUNT(N_ITLB, 1);
        now += 64;
    }
    COUNT(N_CMISS, 1);
    until(&now, bus);
    mem = !second(l, 1);
    COUNT(N_L2MISS, mem);
    out(0, l);
    fetch_line(1, l);
    now += mem ? 56 : 28;
    bus = now;
    charge(from, now);
}

void
cm_read_miss(uintptr_t host, int owed)
{
    slow_read((uint32_t) (host - (uintptr_t) ram), clock_at(cycles, owed));
}

void
cm_write_miss(uintptr_t host, int owed)
{
    slow_write((uint32_t) (host - (uintptr_t) ram), clock_at(cycles, owed));
}

void
cm_code_miss(uint32_t line)
{
    slow_code(line);
}

/* Where a linear address lies in RAM: by the lookup tables, which hold each
   page of RAM after an access to it, or by the page tables (walk) */
static int
place(uint32_t a, int write, int walk, uint32_t *p)
{
    uintptr_t     e  = (write ? writelookup2 : readlookup2)[a >> 12];
    const page_t *pg = page_lookup[a >> 12];

    if (e == (uintptr_t) LOOKUP_INV)
        e = (write ? readlookup2 : writelookup2)[a >> 12];
    if (e != (uintptr_t) LOOKUP_INV)
        *p = (uint32_t) ((e + a) - (uintptr_t) ram);
    else if (pg && (pg->mem >= ram) && (pg->mem < (ram + ((size_t) mem_size << 10))))
        *p = (uint32_t) (pg->mem - ram) + (a & 0xfff);
    else {
        if (cr0 >> 31) {
            uint64_t x;

            if (!walk)
                return 0;
            x = mmutranslate_noabrt(a, 0);
            if (x >> 32)
                return 0;
            a = (uint32_t) x;
        }
        *p = a & rammask;
        return (*p < 0xa0000) || ((*p >= 0x100000) && (*p < (mem_size * 1024u)));
    }
    return *p < (mem_size * 1024u);
}

static void
one(uint32_t a, int write, int64_t from)
{
    uint32_t p;

    if (!place(a, write, 0, &p))
        COUNT(N_DEVICE, 1);
    else if (write) {
        if (armed || !(cm_line[p >> 5] & CM_CHANGED))
            slow_write(p, from);
    } else if (!(cm_line[p >> 5] & CM_DATA))
        slow_read(p, from);
}

void
cm_after(uint32_t a, int size, int write, int32_t before)
{
    if (cpu_state.abrt)
        return;
    COUNT(write ? N_CWRITE : N_CREAD, 1);
    one(a, write, clock_at(before, cpu_state.cm_owed));
    if ((a >> 5) != ((a + size - 1) >> 5))
        one((size == 8) ? (a + 7) : ((a + size - 1) & ~3u), write, clock_at(cycles, cpu_state.cm_owed));
}

#define R(type, name, size)                                                   \
    type cm_read##name(uint32_t s, uint32_t a)                                \
    {                                                                         \
        const int32_t before = cycles;                                        \
        const type    v      = cm_plain_read##name(s, a);                     \
                                                                              \
        cm_after(s + a, size, 0, before);                                     \
        return v;                                                             \
    }
#define W(type, name, size)                                                   \
    void cm_write##name(uint32_t s, uint32_t a, type v)                       \
    {                                                                         \
        const int32_t before = cycles;                                        \
                                                                              \
        cm_plain_write##name(s, a, v);                                        \
        cm_after(s + a, size, 1, before);                                     \
    }
#define RN(type, name, size, btype)                                           \
    type cm_read##name(uint32_t s, uint32_t a, btype b)                       \
    {                                                                         \
        const int32_t before = cycles;                                        \
        const type    v      = cm_plain_read##name(s, a, b);                  \
                                                                              \
        cm_after(s + a, size, 0, before);                                     \
        return v;                                                             \
    }
#define WN(type, name, size, btype)                                           \
    void cm_write##name(uint32_t s, uint32_t a, btype b, type v)              \
    {                                                                         \
        const int32_t before = cycles;                                        \
                                                                              \
        cm_plain_write##name(s, a, b, v);                                     \
        cm_after(s + a, size, 1, before);                                     \
    }

R(uint8_t, b, 1)
R(uint16_t, w, 2)
R(uint32_t, l, 4)
R(uint64_t, q, 8)
R(uint8_t, b_ea, 1)
R(uint16_t, w_ea, 2)
R(uint32_t, l_ea, 4)
W(uint8_t, b, 1)
W(uint16_t, w, 2)
W(uint32_t, l, 4)
W(uint64_t, q, 8)
W(uint8_t, b_ea, 1)
W(uint16_t, w_ea, 2)
W(uint32_t, l_ea, 4)
RN(uint8_t, b_n, 1, uint32_t)
RN(uint16_t, w_n, 2, uint32_t *)
RN(uint32_t, l_n, 4, uint32_t *)
RN(uint8_t, b_n2, 1, uint32_t)
RN(uint16_t, w_n2, 2, uint32_t *)
RN(uint32_t, l_n2, 4, uint32_t *)
WN(uint8_t, b_n, 1, uint32_t)
WN(uint16_t, w_n, 2, uint32_t *)
WN(uint32_t, l_n, 4, uint32_t *)

/* ---- code ---- */
void
cm_interpreter(void)
{
    cpu_state.cm_owed = 0;
    at_line           = ~0u;
}

void
cm_instruction(uint32_t a)
{
    uint32_t p;

    if ((a >> 5) == at_line)
        return;
    at_line = a >> 5;
    if (place(a, 0, 1, &p) && !(cm_line[p >> 5] & CM_CODE))
        slow_code(p >> 5);
}

void
cm_block_start(void)
{
    cm_block_lines = 0;
}

static void
block_line(uint32_t a)
{
    uint32_t p;

    if (!place(a, 0, 1, &p))
        return;
    for (int c = 0; c < cm_block_lines; c++) {
        if (cm_block_line[c] == (p >> 5))
            return;
    }
    if (cm_block_lines < CM_CODE_LINES)
        cm_block_line[cm_block_lines++] = p >> 5;
}

/* length of an instruction, near enough to know in which line it ends: prefixes, ModRM, offsets, numbers */
static int
length(uint8_t op, uint32_t rest)
{
    int k = 1, o32 = use32 != 0, a32 = use32 != 0, two = 0, m = 0, imm = 0;
    while ((op == 0x66) || (op == 0x67) || (op == 0xf0) || (op == 0xf2) || (op == 0xf3) || ((op & 0xe7) == 0x26) || (op == 0x64) || (op == 0x65)) { if (op == 0x66) o32 = !o32; if (op == 0x67) a32 = !a32; op = rest; rest >>= 8; k++; if (k > 3) break; }
    if (op == 0x0f) { op = rest; rest >>= 8; k++; two = 1; }
    if (two) { m = !(((op & 0xf0) == 0x80) || (op == 0x31) || (op == 0xa2) || (op == 0x77) || ((op & 0xf8) == 0xc8) || ((op & 0xf6) == 0xa0)); if ((op & 0xf0) == 0x80) imm = o32 ? 4 : 2; if ((op == 0xa4) || (op == 0xac) || (op == 0xba) || ((op >= 0x71) && (op <= 0x73))) imm = 1; }
    else if (op < 0x40) { m = (op & 7) < 4; if ((op & 7) == 4) imm = 1; if ((op & 7) == 5) imm = o32 ? 4 : 2; }
    else if (op < 0x60) ;
    else if (op < 0x70) { if (op == 0x68) imm = o32 ? 4 : 2; if (op == 0x6a) imm = 1; if ((op == 0x69) || (op == 0x6b)) m = 1, imm = (op == 0x6b) ? 1 : o32 ? 4 : 2; }
    else if (op < 0x80) imm = 1;
    else if (op < 0x90) { m = 1; if (op < 0x84) imm = (op == 0x81) ? (o32 ? 4 : 2) : 1; }
    else if (op < 0xa0) imm = (op == 0x9a) ? (o32 ? 6 : 4) : 0;
    else if (op < 0xb0) imm = (op < 0xa4) ? (a32 ? 4 : 2) : (op == 0xa8) ? 1 : (op == 0xa9) ? (o32 ? 4 : 2) : 0;
    else if (op < 0xc0) imm = (op < 0xb8) ? 1 : o32 ? 4 : 2;
    else if ((op == 0xc0) || (op == 0xc1) || (op == 0xc6)) m = 1, imm = 1; else if (op == 0xc7) m = 1, imm = o32 ? 4 : 2; else if ((op == 0xc2) || (op == 0xca)) imm = 2; else if ((op == 0xc4) || (op == 0xc5)) m = 1;
    else if (op == 0xc8) imm = 3; else if (op == 0xcd) imm = 1; else if ((op >= 0xd0) && (op < 0xd4)) m = 1; else if ((op >= 0xd8) && (op < 0xe0)) m = 1; else if ((op >= 0xe0) && (op < 0xe8)) imm = 1;
    else if ((op == 0xe8) || (op == 0xe9)) imm = o32 ? 4 : 2; else if (op == 0xea) imm = o32 ? 6 : 4; else if (op == 0xeb) imm = 1; else if ((op == 0xfe) || (op == 0xff)) m = 1;
    else if ((op == 0xf6) || (op == 0xf7)) { m = 1; if (!(rest & 0x30)) imm = (op == 0xf6) ? 1 : o32 ? 4 : 2; }
    if (m) { const int mod = (rest >> 6) & 3, rm = rest & 7; k++; if (mod != 3) { if (a32) { if (rm == 4) { k++; if (!mod && (((rest >> 8) & 7) == 5)) k += 4; } if (mod == 1) k++; if ((mod == 2) || (!mod && (rm == 5))) k += 4; } else { if (mod == 1) k++; if ((mod == 2) || (!mod && (rm == 6))) k += 2; } } }
    return k + imm;
}

void
cm_block_instruction(uint32_t a, uint8_t op, uint32_t rest)
{
    block_line(a);
    block_line(a + length(op, rest) - 1);
}

/* ---- the counts between two RDTSC far apart, for the checks ---- */
void
cm_rdtsc(void)
{
    static FILE    *f;
    static uint64_t last;
    static uint64_t was[COUNTS];
    static double   least = 20000;

    if (!f) {
        f = fopen(getenv("BX_CM_LOG"), "w");
        if (!f)
            fatal("BX_CM_LOG\n");
        if (getenv("BX_CM_LEAST"))
            least = atof(getenv("BX_CM_LEAST"));
        setvbuf(f, NULL, _IOLBF, 4096);
    }
    if ((double) (tsc - last) >= least) {
        fprintf(f, "%llu", (unsigned long long) (tsc - last));
        for (int c = 0; c < COUNTS; c++)
            fprintf(f, " %s %llu", count_name[c], (unsigned long long) (count[c] - was[c]));
        fputc('\n', f);
    }
    last = tsc;
    memcpy(was, count, sizeof(was));
    if (getenv("BX_CM_COLD")) { /* as the program that reads traces does */
        memset(l2, 0, sizeof(l2));
        forget_pages();
        last_page = at_line = ~0u;
    }
}
