/* Random programs (--random): ring 3 code on expand-down DS and SS with base 0, limits, bases, page tables,
   breakpoints and code changing under it, faults caught by a handler that skips the instruction or mends the page.
   Each seed prints one line: the TSC each pass of the recompiler ended at, and hashes of the state, the memory and
   the timer after the last one. There is no pass or fail: the same seeds on two builds must give the same lines, but
   for the TSCs of mode 1 programs where a build makes more or fewer versions of a block.

   Environment, for looking into a seed: RANDOM_MODE=0|1 (the mode, otherwise from the seed), RANDOM_NOTIMER=1 (no
   timer interrupt), RANDOM_DUMP=<file> (the guest's memory at the end). */
static uint64_t rnd_s, rnd_seed;
static uint32_t
rnd_r(uint32_t n)
{
    uint64_t z = (rnd_s += 0x9e3779b97f4a7c15ull);
    z          = (z ^ (z >> 30)) * 0xbf58476d1ce4e5b9ull;
    z          = (z ^ (z >> 27)) * 0x94d049bb133111ebull;
    return (uint32_t) ((z ^ (z >> 31)) % n);
}
#define RND_GDT   0x00a00000u
#define RND_IDT   0x00a01000u
#define RND_TSS   0x00a02000u
#define RND_STK0  0x00a08000u
#define RND_STKV  0x00a0c000u
#define RND_VAR   0x00a10000u
#define RND_HASH  (RND_VAR + 0)
#define RND_NFLT  (RND_VAR + 4)
#define RND_CTR   (RND_VAR + 8)
#define RND_LCG   (RND_VAR + 12)
#define RND_ACC   (RND_VAR + 16)
#define RND_SAVE  (RND_VAR + 20)
#define RND_SRET  (RND_VAR + 24)
#define RND_IRQS  (RND_VAR + 28)
#define RND_VEC   (RND_VAR + 0x80)
#define RND_TAB   (RND_VAR + 0x100)
#define RND_POOL  (RND_VAR + 0x200)
#define RND_SPOOL (RND_VAR + 0x400)
#define RND_LSS   (RND_VAR + 0x600)
#define RND_SRV   0x00a20000u
#define RND_MAP   0x00800000u
#define RND_CODE  0x00140000u
#define RND_PT    0x00021000u
#define RND_NB    26
#define RND_GEN   0x00b00000u
#define RND_NGEN  64
#define RND_NSRV  10
static uint32_t rnd_pc, rnd_low, rnd_b[RND_NB], rnd_patch[RND_NB];
static int      rnd_smc, rnd_mode, rnd_pg, rnd_period, rnd_count, rnd_pii;

static void l1(uint32_t v) { *harness_ram_ptr(rnd_pc++) = (uint8_t) v; }
static void l4(uint32_t v) { memcpy(harness_ram_ptr(rnd_pc), &v, 4); rnd_pc += 4; }
/* One instruction: hex bytes, % a dword, $ a byte, # a word; its length goes into the map for the fault handler */
static void
I(const char *f, ...)
{
    const uint32_t at = rnd_pc;
    va_list        ap;

    va_start(ap, f);
    while (*f) {
        if (*f == '%') { l4(va_arg(ap, uint32_t)); f++; }
        else if (*f == '$') { l1(va_arg(ap, uint32_t)); f++; }
        else if (*f == '#') { uint32_t v = va_arg(ap, uint32_t); l1(v); l1(v >> 8); f++; }
        else if (*f == ' ') f++;
        else { unsigned v; sscanf(f, "%2x", &v); l1(v); f += 2; }
    }
    va_end(ap);
    *harness_ram_ptr(RND_MAP + (at & 0x7ffff)) = (uint8_t) (rnd_pc - at);
}
static uint32_t rnd_fwd(void) { return RND_CODE + 0x400; } /* the hub */
static void rnd_jmp(uint32_t d) { l1(0xe9); l4(d - (rnd_pc + 4)); }
static void rnd_jcc(int cc, uint32_t d) { l1(0x0f); l1(0x80 | cc); l4(d - (rnd_pc + 4)); }

/* Low code: pages 0Dh, 12h (ring 3), 13h (V86): data stays off them, but for the patches */
static uint32_t
rnd_clean(uint32_t a, uint32_t below)
{
    static const uint32_t c[3] = { 0xd000, 0x12000, 0x13000 };
    for (int i = 0; i < 3; i++)
        if ((a + 0x120 >= c[i] + 0x100) && (a < c[i] + 0x800 + below))
            a = 0x200000 + (a & 0xfff) + below;
    if ((a >= 0x1fe00) && (a < 0x27000))
        a -= 0x4000;
    return a;
}
static uint32_t
rnd_addr1(void)
{
    const uint32_t r = rnd_r(100);
    if (r < 32) return 0x200000 + (rnd_r(3) ? rnd_r(0x2000) * 4 : rnd_r(0x8000));
    if (r < 47) return rnd_low + rnd_r(0x1ff00 - rnd_low) / (rnd_r(2) ? 1 : 1);
    if (r < 63) return rnd_low + rnd_r(28) - 14;
    if (r < 69) return rnd_r(rnd_low ? rnd_low : 1);
    if (r < 77) return 0x10000 + rnd_r(20) - 10;
    if (r < 86) return ((0xa + rnd_r(0x15)) << 12) - rnd_r(10);
    if (r < 95) return 0u - 1 - rnd_r(20);
    if (r < 97) return rnd_r(12);
    if (r < 99) return 0x400000 + rnd_r(0x40);
    return rnd_r(0xffffffff);
}
static uint32_t rnd_addr(void) { return rnd_clean(rnd_addr1(), 0); }
static uint32_t
rnd_stk(void)
{
    const uint32_t r = rnd_r(100);
    if (r < 55) return 0x208000 + rnd_r(0x700) * (rnd_r(4) ? 4 : 1);
    if (r < 72) return rnd_low + rnd_r(40);
    if (r < 80) return 0x10000 + rnd_r(40) - 4;
    if (r < 88) return rnd_r(10);
    if (r < 95) return 0u - 1 - rnd_r(40);
    return rnd_clean(0xb000 + rnd_r(0xe000), 0x500);
}
static uint32_t
rnd_limit(int any)
{
    static const uint32_t l[12] = { 0xa7a1, 0x97a1, 0x9000, 0x10000, 1, 0x1000, 0xffff, 0xb7fe, 0xc003, 0x10001, 0x12345, 0x11000 };
    return l[rnd_r(any ? 12 : 9)];
}
static void
rnd_desc(int kind, uint32_t *lo, uint32_t *hi)
{
    uint32_t base = 0, lim, acc = 0xf6, g = 0x40;

    switch (kind) {
        case 0: lim = rnd_low - 1; break;
        case 1: lim = rnd_limit(0) - 1; break;
        case 2: lim = 0xfffff; acc = 0xf2; g = 0xc0; break;
        case 3: lim = rnd_r(2) ? 0xcffe : 0x20f; acc = 0xf2; g = (lim == 0x20f) ? 0xc0 : 0x40; break;
        case 4: lim = rnd_limit(1) - 1; break;
        case 5: lim = rnd_limit(0) - 1; base = rnd_r(2) ? 0x1000 : 0x10; break;
        case 6: lim = rnd_low - 1; g = 0; break;
        default: lim = rnd_low - 1; acc = 0xf4; break;
    }
    if ((lim == 0xffff || lim == 0x8fff || lim == 0xfff) && (acc == 0xf6) && rnd_r(2)) { g |= 0x80; lim >>= 12; }
    *lo = (lim & 0xffff) | (base << 16);
    *hi = ((base >> 16) & 0xff) | (acc << 8) | (lim & 0xf0000) | (g << 16) | (base & 0xff000000);
}
static int rnd_kind(int slot) { static const int m0[7] = { 0, 1, 2, 3, 1, 7, 6 }, m1[7] = { 0, 4, 2, 3, 4, 5, 6 }; return rnd_mode ? m1[slot] : m0[slot]; }
static uint32_t
rnd_sel(int is_ss)
{
    static const uint8_t s[16] = { 0, 0, 0, 0, 0, 0, 1, 1, 1, 2, 3, 4, 4, 5, 0, 6 };
    int k = s[rnd_r(16)];
    if (is_ss && (k == 6)) k = rnd_r(3) ? 0 : 6;
    return ((8 + k) << 3) | 3;
}

static void rnd_lcg(int shift) { I("646905%%", RND_LCG, 0x08088405); I("05%", 0x3c6ef35f); I("64a3%", RND_LCG); I("c1e8$", shift); }
static void
rnd_set(int reg)
{
    if (rnd_r(3)) { rnd_lcg(26); I("648b$85%", 4 | (reg << 3), RND_POOL); }
    else I("$%", 0xb8 | reg, rnd_addr());
}
/* ModRM for one of EBX, ESI, EDI (DS), EBP, ESP (SS) */
static void
rnd_modrm(int reg, uint32_t imm, int immn, const char *op, int areg)
{
    const uint32_t at  = rnd_pc;
    const int      mod = rnd_r(8);

    for (; *op; op += 2) { unsigned v; sscanf(op, "%2x", &v); l1(v); }
    reg <<= 3;
    if (areg == 4) {
        if (mod < 5) { l1(reg | 4); l1(0x24); } else { l1(0x44 | reg); l1(0x24); l1(4 * rnd_r(4)); }
    } else if (mod < 4 && (areg != 5)) l1(reg | areg);
    else if (mod < 6) { l1(0x40 | reg | areg); l1(rnd_r(16) - 8); }
    else if (mod == 6) { l1(0x80 | reg | areg); l4(rnd_r(2) ? rnd_r(0x40) : 0); }
    else { l1(0x44 | reg); l1((rnd_r(4) << 6) | (((rnd_r(2) ? 4 : 7) << 3)) | areg); l1(rnd_r(8)); }
    while (immn--) { l1(imm); imm >>= 8; }
    *harness_ram_ptr(RND_MAP + (at & 0x7ffff)) = (uint8_t) (rnd_pc - at);
}
typedef struct { const char *op; int reg; int imm; } rnd_op_t; /* reg: digit, -1 EAX/ECX/EDX, -2 a byte register, -3 any for a store, -4 mm */
static const rnd_op_t rnd_ops[] = {
    { "8a", -2, 0 }, { "668b", -1, 0 }, { "8b", -1, 0 }, { "8b", -1, 0 }, { "8b", -1, 0 }, { "88", -2, 0 }, { "6689", -3, 0 }, { "89", -3, 0 }, { "89", -3, 0 }, { "89", -3, 0 },
    { "c6", 0, 1 }, { "66c7", 0, 2 }, { "c7", 0, 4 }, { "00", -2, 0 }, { "6601", -1, 0 }, { "01", -3, 0 }, { "03", -1, 0 }, { "6603", -1, 0 }, { "02", -2, 0 }, { "13", -1, 0 },
    { "39", -3, 0 }, { "3b", -1, 0 }, { "84", -2, 0 }, { "85", -1, 0 }, { "ff", 0, 0 }, { "ff", 1, 0 }, { "fe", 0, 0 }, { "66ff", 1, 0 }, { "83", 0, 1 }, { "83", 4, 1 }, { "83", 7, 1 }, { "81", 6, 4 },
    { "80", 1, 1 }, { "c1", 4, 1 }, { "d1", 0, 0 }, { "d1", 7, 0 }, { "c1", 5, 1 }, { "f7", 2, 0 }, { "f7", 3, 0 }, { "f7", 0, 4 }, { "f6", 0, 1 }, { "66f7", 2, 0 }, { "f7", 4, 0 }, { "87", -1, 0 }, { "86", -2, 0 },
    { "0fb6", -1, 0 }, { "0fb7", -1, 0 }, { "0fbe", -1, 0 }, { "0fbf", -1, 0 }, { "0faf", -1, 0 }, { "69", -1, 4 }, { "ff", 6, 0 }, { "8f", 0, 0 }, { "0fba", 5, 1 }, { "0fba", 4, 1 }, { "0fb1", -1, 0 }, { "0fc1", -1, 0 },
    { "0fa4", -1, 1 }, { "0f95", 0, 0 }, { "8c", 3, 0 }, { "8c", 2, 0 }, { "0fc7", 1, 0 }, { "c5", 0, 0 }, { "8e", 3, 0 },
    { "d9", 0, 0 }, { "d9", 0, 0 }, { "d9", 2, 0 }, { "d9", 3, 0 }, { "dd", 0, 0 }, { "dd", 0, 0 }, { "dd", 3, 0 }, { "dd", 3, 0 }, { "dd", 2, 0 }, { "db", 0, 0 }, { "db", 2, 0 }, { "db", 3, 0 }, { "df", 0, 0 }, { "df", 3, 0 }, { "df", 5, 0 }, { "df", 7, 0 },
    { "d8", 0, 0 }, { "d8", 1, 0 }, { "d8", 3, 0 }, { "dc", 0, 0 }, { "dc", 1, 0 }, { "dc", 5, 0 }, { "da", 0, 0 }, { "de", 0, 0 }, { "db", 5, 0 }, { "db", 7, 0 }, { "d9", 7, 0 }, { "dd", 7, 0 },
    { "0f6f", -4, 0 }, { "0f7f", -4, 0 }, { "0f6e", -4, 0 }, { "0f7e", -4, 0 }, { "0ffe", -4, 0 }, { "0fef", -4, 0 }, { "0f62", -4, 0 }, { "0f6a", -4, 0 },
};
static void
rnd_mem(int areg, int in_loop)
{
    const rnd_op_t *o   = &rnd_ops[rnd_r(sizeof(rnd_ops) / sizeof(rnd_ops[0]))];
    int            reg = o->reg;

    if ((!strcmp(o->op, "8e") || !strcmp(o->op, "c5")) && rnd_r(4)) o++;
    if (areg == 4 && !strcmp(o->op, "8f")) areg = 5;
    reg = o->reg;
    if (reg == -1) { reg = rnd_r(3); if (in_loop && (reg == 1)) reg = 0; }
    else if (reg == -2) { static const uint8_t b[6] = { 0, 2, 4, 6, 1, 5 }; reg = b[rnd_r(in_loop ? 4 : 6)]; }
    else if (reg == -3) reg = rnd_r(8);
    else if (reg == -4) { reg = rnd_r(4); if (rnd_r(6)) I("0f77"); }
    rnd_modrm(reg, (o->imm == 1) ? rnd_r(32) : rnd_r(0x7fffffff), o->imm, o->op, areg);
}
static void
rnd_stack(int n)
{
    static const char *const s[] = { "50", "51", "52", "6650", "6a81", "58", "5a", "59", "6658", "9c", "60", "68%", "06", "1e58", "8f0424", "ff3424", "010424", "8b0424", "890424", "8b442404" };
    while (n--) {
        int c = rnd_r(24);
        if (c < 20) { if (c == 11) I(s[c], rnd_r(0xffffffff)); else if (c == 13) { I("1e"); I("58"); } else I(s[c]); }
        else if (c == 20) { I("e800000000"); I("58"); }
        else if (c == 21) { I("c8080000"); I("c9"); }
        else if (c == 22) { I("e801000000"); l1(0x90); I("83c404"); }
        else I("83ec$", 4 * rnd_r(5));
    }
}
static const int rnd_areg[8] = { 3, 3, 3, 6, 6, 7, 5, 4 };

static void
rnd_body(int n)
{
    static const int seg[4] = { 3, 6, 7, 5 };

    while (n--) {
        const uint32_t r = (rnd_smc && rnd_r(2)) ? 96 : rnd_r(100);

        if (r < 16) rnd_set(seg[rnd_r(4)]);
        else if (r < 20) { if (rnd_r(3)) { rnd_lcg(26); I("648b2485%", RND_SPOOL); } else I("bc%", rnd_stk()); }
        else if (r < 58) { for (int c = 1 + rnd_r(4); c; c--) rnd_mem(rnd_areg[rnd_r(8)], 0); }
        else if (r < 68) rnd_stack(1 + rnd_r(4));
        else if (r < 71) { I("640105%", RND_ACC); I("64c105%$", RND_ACC, 7); }
        else if (r < 79) { /* a loop that may be unrolled, its address moving over a limit */
            static const int st[8] = { 1, 2, 4, 4, 8, -4, 3, 0x1000 };
            const int k = seg[rnd_r(4)];
            uint32_t  top;
            int       step = st[rnd_r(8)];
            uint32_t  a    = rnd_r(3) ? (rnd_low - rnd_r(24)) : rnd_addr();
            if (step < 0) a += 40;
            I("$%", 0xb8 | k, rnd_clean(a, 0));
            I("b9%", 2 + rnd_r(28));
            top = rnd_pc;
            for (int c = 1 + rnd_r(2); c; c--) rnd_mem(k, 1);
            I("81$%", 0xc0 | k, (uint32_t) step);
            I("49");
            if (rnd_pc - top < 120) I("75$", top - (rnd_pc + 2));
        }
        else if (r < 84) { /* DS */
            const uint32_t s = rnd_sel(0);
            switch (rnd_r(3)) { case 0: I("b8%", s); I("8ed8"); break; case 1: I("6a$", s); I("1f"); break; default: I("b8%", s); I("50"); I("1f"); break; }
        }
        else if (r < 87) { /* SS and ESP */
            const uint32_t s = rnd_sel(1);
            if (rnd_r(3)) { I("b8%", s); I("8ed0"); I("bc%", rnd_stk()); }
            else I("640fb225%", RND_LSS + 8 * rnd_r(8));
        }
        else if (r < 90) { /* another descriptor, perhaps loaded */
            const int slot = rnd_r(3) ? rnd_r(2) : 4;
            uint32_t  lo, hi;
            rnd_desc(rnd_kind(slot), &lo, &hi);
            I("64c705%%", RND_GDT + (8 + slot) * 8, lo); I("64c705%%", RND_GDT + (8 + slot) * 8 + 4, hi);
            if (rnd_r(2)) { I("b8%", ((8 + slot) << 3) | 3); I("8ed8"); }
        }
        else if (r < 94) I("cd$", 0x40 + rnd_r(RND_NSRV));
        else if (r < 96) { const int k = rnd_r(RND_NB); if (rnd_patch[k]) { if (rnd_r(2)) I("c705%%", rnd_patch[k], 0x01010101 * rnd_r(4)); else { I("bb%", rnd_patch[k] + rnd_r(4)); I("8803"); } } }
        else if ((r < 97) && rnd_r(4)) { /* a page of data that turns into code: written through DS, run, written again */
            const uint32_t x = RND_GEN + rnd_r(RND_NGEN) * 0x1000 + rnd_r(4) * 0x40;
            for (int k = 1 + rnd_r(3); k; k--) {
                for (int j = rnd_r(3); j; j--) { if (rnd_r(4)) I("c705%%", x + 4, rnd_r(0xffffffff)); else I("c605%$", x + 4 + rnd_r(4), rnd_r(256)); }
                for (int j = rnd_r(4); j; j--) { I("bb%", rnd_pc + 10); rnd_jmp(x + 3); I("01c5"); }
            }
            I("bd%", rnd_addr());
        }
        else if (r < 97) { if (rnd_r(3)) I("9bdbe3"), I("0f77"); else { I("ad"); I("ab"); } }
        else if (r < 98) { I("b9%", rnd_r(9)); I(rnd_r(2) ? "f3a5" : "f3a4"); I("fc"); }
        else if (r < 99) { if (rnd_pii) { I("89e1"); I("ba%", rnd_pc + 7); I("0f34"); } } /* SYSENTER, comes back by SYSEXIT */
        else if (!rnd_mode) { I("0f31"); I("640105%", RND_ACC); }
        /* branches within the block */
        if (!rnd_r(12)) { I("a8$", 1 << rnd_r(8)); I("7402"); I("d1c0"); }
    }
}

static uint32_t
rnd_page(void)
{
    static const uint32_t p[14] = { 0, 1, 9, 0xa, 0xb, 0xc, 0xe, 0xf, 0x10, 0x11, 0x15, 0x200, 0x204, 0x208 };
    const int             c     = rnd_r(16);
    return (c < 14) ? p[c] : ((c == 14) ? 0xd : 0x12);
}
static void
rnd_service(int k)
{
    rnd_pc = RND_SRV + k * 0x400;
    I("60"); I("1e"); I("06");
    for (int n = 1 + rnd_r(3); n; n--) {
        switch (rnd_r(15)) {
            case 0: I("0f20d8"); I("0f22d8"); break;
            case 1: I("640f013d%", rnd_addr()); break;
            case 2: case 3: case 4: case 5: {
                static const uint32_t f[6] = { 0xb, 0xe, 0x15, 0x210, 0x211, 0x205 };
                const uint32_t        p    = rnd_page();
                const int             code = (p == 0xd) || (p == 0x12);
                uint32_t              e;
                switch (rnd_r(6)) { case 0: e = 0; break; case 1: e = (p << 12) | 5; break; case 2: e = (p << 12) | 3; break; case 3: case 4: e = (code ? p : f[rnd_r(6)]) << 12 | 7; break; default: e = (p << 12) | 7; }
                I("64c705%%", RND_PT + p * 4, e);
                switch (rnd_r(4)) { case 0: break; case 1: I("0f20d8"); I("0f22d8"); break; default: I("640f013d%", p << 12); }
                break;
            }
            case 6: case 7: /* ring 0 through a wide DS */
                I("b8%", rnd_sel(0)); I("8ed8"); I("a1%", rnd_addr()); I("a3%", rnd_addr()); I("66a3%", rnd_addr()); break;
            case 8: /* a data breakpoint, or none */
                I("b8%", rnd_addr() & ~3u); I("0f23c0"); I("b8%", rnd_r(2) ? 0x000d0001 : (rnd_r(2) ? 0x000f0001 : 0)); I("0f23f8"); break;
            case 9: I("31c0"); I("0f23f8"); I("0f20c0"); I("35%", 0x10000); I("0f22c0"); break;
            case 10: I("b0$", rnd_r(2)); I(rnd_r(2) ? "e6e6" : "e6e3"); break; /* a mapping made or undone, by another thread */
            case 11: I("e6e5"); if (!rnd_r(6)) I("e6e7"); break;
            case 12: /* A20 off for a few accesses */
                I("b8%", rnd_sel(0)); I("8ed8"); I("30c0"); I("e6e2"); I("a1%", 0x10000 + rnd_r(0x400) * 4); I("8b0d%", 0x110000 + rnd_r(0x400) * 4); I("a3%", 0x204000 + rnd_r(64)); I("b001"); I("e6e2"); break;
            default: { /* V86 and back */
                I("648925%", RND_SAVE); I("64c705%%", RND_TSS + 4, RND_STKV);
                I("6a00"); I("6a00"); I("68%", 0x900); I("68%", 0xa00); I("68%", 0x1400); I("68%", 0x7ffe - 2 * rnd_r(4)); I("68%", 0x23002); I("68%", 0x1300); I("68%", 0x100 + 0x80 * rnd_r(4));
                I("64c705%%", RND_SRET, rnd_pc + 12); I("cf");
                break;
            }
        }
    }
    I("07"); I("1f"); I("61"); I("cf");
    if (rnd_pc > RND_SRV + (k + 1) * 0x400) { fprintf(stderr, "service too long\n"); exit(1); }
}

static void
rnd_setup(void)
{
    uint32_t lo, hi, p, common = RND_SRV + 0x8000;

    harness_setup_pm32(RND_GDT, RND_SRV + 0xc000, RND_STK0, rnd_pg, 0, RND_IDT);
    if (getenv("RANDOM_NOTIMER")) rnd_period = 0;
    harness_timer_period = rnd_period;
    rnd_s                 = rnd_seed * 1000003 + 77;
    gdt.limit            = 16 * 8 - 1;
    harness_mem_w32(RND_GDT + 40, (RND_TSS << 16) | 103); harness_mem_w32(RND_GDT + 44, 0x8900 | ((RND_TSS >> 16) & 0xff));
    tr.seg = 0x28; tr.base = RND_TSS; tr.limit = tr.limit_high = 103; tr.limit_low = 0; tr.access = 0x8b; tr.ar_high = 0;
    harness_mem_w32(RND_TSS + 4, RND_STK0); harness_mem_w32(RND_TSS + 8, 0x10); harness_mem_w16(RND_TSS + 102, 104);
    if (rnd_pg) {
        memset(harness_ram_ptr(0x25000), 0, 4096);
        harness_mem_w32(0x20000 + 1023 * 4, 0x25007); harness_mem_w32(0x25000 + 1023 * 4, 0x00c00007);
    }
    for (int s = 0; s < 7; s++) { rnd_desc(rnd_kind(s), &lo, &hi); harness_mem_w32(RND_GDT + (8 + s) * 8, lo); harness_mem_w32(RND_GDT + (8 + s) * 8 + 4, hi); }
    for (int c = 0; c < 64; c++) { harness_mem_w32(RND_POOL + 4 * c, rnd_addr()); harness_mem_w32(RND_SPOOL + 4 * c, rnd_stk()); }
    for (int c = 0; c < 8; c++) { harness_mem_w32(RND_LSS + 8 * c, rnd_stk()); harness_mem_w32(RND_LSS + 8 * c + 4, rnd_sel(1)); }
    for (uint32_t a = 0x9000; a < 0x18000; a += 4) harness_mem_w32(a, a * 0x9e3779b9u >> (a & 7));
    for (uint32_t a = 0x200000; a < 0x20a000; a += 4) harness_mem_w32(a, (a & 12) ? a * 0x9e3779b9u : 0x3f800000 + (a << 3));
    for (uint32_t a = RND_GEN; a < RND_GEN + RND_NGEN * 0x1000; a += 0x40) { harness_mem_w32(a, 0xb8000000); harness_mem_w32(a + 4, a); harness_mem_w32(a + 8, 0xe3ff); }
    harness_mem_w32(RND_CTR, rnd_count); harness_mem_w32(RND_LCG, rnd_r(0xffffffff));

    /* The fault handler */
    for (int v = 0; v < 0x20; v++) {
        rnd_pc = RND_SRV + 0x7000 + v * 16;
        harness_install_idt_gate32(RND_IDT, v, 8, rnd_pc, 3);
        if (!((v == 8) || ((v >= 10) && (v <= 14)) || (v == 17))) I("6a00");
        I("6a$", v); rnd_jmp(common);
    }
    rnd_pc = common;
    I("60"); I("1e"); I("06"); I("0fa0"); I("b8%", 0x23); I("8ee0"); I("8ed8");
    I("ff05%", RND_NFLT); I("8b442430"); I("8b4c242c"); I("ff048d%", RND_VEC);
    I("a1%", RND_HASH); I("c1c005"); I("0344242c"); I("69c0%", 0x01000193); I("33442430"); I("c1c005"); I("33442434"); I("69c0%", 0x01000193); I("3344243c"); I("03442440");
    I("0f20d2"); I("83f90e"); I("7502"); I("31d0"); I("a3%", RND_HASH);
    I("f605%0f", RND_NFLT); I("7508"); I("c7442408%", 0x43); /* now and then a DS that works again */
    I("813d%%", RND_NFLT, 6000); rnd_jcc(3, common + 0x200);
    I("83f901"); rnd_jcc(4, common + 0x180); /* #DB */
    I("83f90e"); rnd_jcc(5, common + 0x100);
    I("81fa%", 0x1000000); rnd_jcc(3, common + 0x100);
    I("c1ea0c"); I("89d1"); I("c1e10c"); I("83c907"); I("8b0495%", RND_PT); I("83e0$", (uint32_t) -97); I("39c8"); rnd_jcc(4, common + 0x100);
    I("890c95%", RND_PT); I("0f20d2"); I("0f013a"); rnd_jmp(common + 0x140);
    if (rnd_pc > common + 0x100) { fprintf(stderr, "handler too long\n"); exit(1); }
    rnd_pc = common + 0x100;
    I("8b542434"); I("81e2%", 0x7ffff); I("0fb692%", RND_MAP); I("85d2"); rnd_jcc(4, common + 0x200); I("01542434"); rnd_jmp(common + 0x140);
    rnd_pc = common + 0x140;
    I("0fa1"); I("07"); I("1f"); I("61"); I("83c408"); I("cf");
    rnd_pc = common + 0x180;
    I("0f21f0"); I("3105%", RND_HASH); I("31c0"); I("0f23f0"); rnd_jmp(common + 0x140);
    rnd_pc = common + 0x200;
    I("b001"); I("e6f0"); I("f4");
    /* INT 5Eh the end, 5Fh back from V86, 20h the timer, SYSENTER's entry */
    rnd_pc = RND_SRV + 0x9000; harness_install_idt_gate32(RND_IDT, 0x5e, 8, rnd_pc, 3);
    I("b000"); I("e6f0"); I("f4");
    rnd_pc = RND_SRV + 0x9040; harness_install_idt_gate32(RND_IDT, 0x5f, 8, rnd_pc, 3);
    I("b8%", 0x23); I("8ee0"); I("64c705%%", RND_TSS + 4, RND_STK0); I("648b25%", RND_SAVE); I("64ff25%", RND_SRET);
    rnd_pc = RND_SRV + 0x9080; harness_install_idt_gate32(RND_IDT, 0x20, 8, rnd_pc, 3);
    I("36ff05%", RND_IRQS); I("cf");
    rnd_pc = RND_SRV + 0x90c0;
    I("50"); I("64a1%", 0x200010); I("5b"); if (rnd_period) I("fb"); I("0f35");
    for (int k = 0; k < RND_NSRV; k++) { harness_install_idt_gate32(RND_IDT, 0x40 + k, 8, RND_SRV + k * 0x400, 3); rnd_service(k); }
    /* V86 code */
    for (int c = 0; c < 4; c++) {
        static const char *const s[14] = { "a1#", "a3#", "50", "5b", "66a1#", "8b1e#", "891e#", "0106#", "260106#", "40", "66a3#", "31db", "268a1e#", "c606#5a" };
        rnd_pc = 0x13100 + 0x80 * c;
        for (int n = 4 + rnd_r(9); n; n--) I(s[rnd_r(14)], (uint32_t) (rnd_r(4) ? rnd_r(0x2f00) : (0x2f00 + rnd_r(0x40)))); /* below the code pages */
        I("cd5f");
    }
    /* Start, ring 0 */
    rnd_pc = RND_SRV + 0xc000;
    I("9bdbe3");
    if (rnd_pii) { for (int c = 0; c < 3; c++) { I("b9%", 0x174 + c); I("b8%", (c == 0) ? 8 : ((c == 1) ? RND_STK0 - 0x1000 : RND_SRV + 0x90c0)); I("31d2"); I("0f30"); } }
    I("b8%", 0x23); I("8ed8"); I("8ec0"); I("8ee0"); I("8ee8");
    I("68%", (8 << 3) | 3); I("68%", 0x209000); I("68%", rnd_period ? 0x3202 : 0x3002); I("68%", 0x1b); I("68%", RND_CODE); I("cf");
    rnd_pc = RND_CODE;
    I("b8%", (8 << 3) | 3); I("8ed8"); I("bb%", 0x200100); I("89de"); I("89df"); I("89dd"); rnd_jmp(rnd_fwd());
    rnd_pc = rnd_fwd();
    I("64ff0d%", RND_CTR); rnd_jcc(8, RND_CODE + 0x500); rnd_lcg(27); I("64ff2485%", RND_TAB);
    rnd_pc = RND_CODE + 0x500; I("cd5e");
    /* The blocks: most from 141000h on, some on low pages */
    p = RND_CODE + 0x1000;
    for (int i = 0; i < RND_NB; i++) {
        if (i == 0) rnd_b[i] = 0xd100; else if (i == 1) rnd_b[i] = 0xd480; else if (i == 2) rnd_b[i] = 0x12100; else { rnd_b[i] = p + rnd_r(40); p += 0x600; }
        rnd_patch[i] = rnd_r(3) ? 0 : ((rnd_b[i] + 7) & ~3u);
    }
    for (int c = 0; c < 32; c++) harness_mem_w32(RND_TAB + 4 * c, rnd_b[rnd_r(RND_NB)]);
    for (int i = 0; i < RND_NB; i++) {
        const uint32_t room = (i < 3) ? 0x380 : 0x5c0;
        rnd_pc = rnd_b[i];
        if (rnd_patch[i]) { while (rnd_pc < rnd_patch[i] - 1) I("90"); I("05%", 0x01010101 * rnd_r(4)); }
        for (int n = (i < 3) ? 1 + rnd_r(3) : 2 + rnd_r(11); n && (rnd_pc < rnd_b[i] + room - 0x150); n--) rnd_body(1);
        switch (rnd_r(5)) {
            case 0: I("a8$", 1 << rnd_r(8)); rnd_jcc(4 + rnd_r(2), rnd_b[rnd_r(RND_NB)]); rnd_jmp(rnd_fwd()); break;
            case 1: if (i + 1 < RND_NB) { rnd_jmp(rnd_b[i + 1]); break; } /* fall through */
            default: rnd_jmp(rnd_fwd()); break;
        }
        if (rnd_pc > rnd_b[i] + room) { fprintf(stderr, "seed %llu block %i too long %x\n", (unsigned long long) rnd_seed, i, rnd_pc - rnd_b[i]); exit(1); }
    }
}

int
dynarec_run_random_programs(const char *cpu, uint64_t from, uint64_t to, int interp)
{
    uint64_t t[16], h, th;

    for (rnd_seed = from; rnd_seed < to; rnd_seed++) {
        static const char *const fam[3] = { "pentium2_deschutes", "pentium_p55c", "k6_2" };
        uint64_t                 m      = 14695981039346656037ull;
        rnd_s      = rnd_seed;
        rnd_mode   = !rnd_r(4);
        if (getenv("RANDOM_MODE")) rnd_mode = atoi(getenv("RANDOM_MODE"));
        rnd_smc    = !rnd_r(4);
        rnd_pg     = !!rnd_r(8);
        rnd_period = (!rnd_mode && !rnd_r(3)) ? 400 + rnd_r(6000) : 0;
        rnd_count  = 150 + rnd_r(900);
        const char *f = cpu ? cpu : fam[rnd_r(4) & 3 ? rnd_r(3) : 0];
        rnd_low    = rnd_r(2) ? 0xa7a1 : rnd_limit(0);
        rnd_pii    = !strcmp(f, "pentium2_deschutes");
        harness_init_machine(f, 16);
        timing_passes(rnd_setup, !interp, 3000000, t, &h, &th);
        for (uint32_t a = 0; a < 0x1000000; a += 8) { uint64_t v; memcpy(&v, harness_ram_ptr(a), 8); m = (m ^ v) * 1099511628211ull; }
        if (getenv("RANDOM_DUMP")) { FILE *df = fopen(getenv("RANDOM_DUMP"), "wb"); fwrite(harness_ram_ptr(0), 1, 0x1000000, df); fclose(df); }
        printf("random %llu %s mode%i smc %i pg %i T %i low %x n %i D:", (unsigned long long) rnd_seed, f, rnd_mode, rnd_smc, rnd_pg, rnd_period, rnd_low, rnd_count);
        for (int p = 0; p < harness_dyn_passes; p++) printf(" %llu", (unsigned long long) t[p]);
        printf(" S: h %016llx m %016llx t %016llx done %i exit %i flt %u ud %u ss %u gp %u pf %u db %u left %i irqs %u\n", (unsigned long long) h, (unsigned long long) m, (unsigned long long) th, harness_done, harness_exit_code,
               harness_mem_r32(RND_NFLT), harness_mem_r32(RND_VEC + 24), harness_mem_r32(RND_VEC + 48), harness_mem_r32(RND_VEC + 52), harness_mem_r32(RND_VEC + 56), harness_mem_r32(RND_VEC + 4), (int) harness_mem_r32(RND_CTR), harness_mem_r32(RND_IRQS));
        fflush(stdout);
    }
    return 0;
}
