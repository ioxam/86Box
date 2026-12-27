/* harness.c: compares and times builds of the Voodoo triangle renderer without starting 86Box
     harness compare <libA> <libB> <scene>...             recorded triangles: every pixel and counter after every triangle
     harness random  <libA> <libB> <seed> <count> [scene]...  random triangles; modes also taken from the scenes
     harness time    <libA> <libB> <rounds> <scene>...    ns per pixel, the two taking turns; best of the rounds
     harness modes   <lib> <scene>...                     which modes the scenes use, by pixels
     harness code    <lib> <scene> <number> <folder> [seconds]  draws only that mode for so long, then writes its generated code
   HARNESS_INTERPRETER=1 runs compare and random with the recompiler off. HARNESS_MODES=1 makes time list the modes.
   Exit code: 0 equal, 1 different or a register lost, 2 cannot run. */
#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include <stdlib.h>
#include <stdarg.h>
#include <wchar.h>
#include <math.h>
#include <dlfcn.h>
#include <time.h>
#ifdef __APPLE__
#    include <pthread.h>
#endif
#define HAVE_STDARG_H
#include <86box/86box.h>
#include "cpu.h"
#include <86box/device.h>
#include <86box/mem.h>
#include <86box/timer.h>
#include <86box/plat.h>
#include <86box/thread.h>
#include <86box/video.h>
#include <86box/vid_svga.h>
#include <86box/vid_voodoo_common.h>
#include <86box/vid_voodoo_regs.h>
#include <86box/vid_voodoo_texture.h>
#undef dithersub /* a macro of 86Box for a register field */

#define FB_SIZE  ((16 << 20) + 65536)
#define Y_FLIP   (1 << 17) /* fbzMode: y counts from the bottom */
#define CLIPPING 1         /* fbzMode */
#define TEXELS   (256 * 256 + 128 * 128 + 64 * 64 + 32 * 32 + 16 * 16 + 8 * 8 + 4 * 4 + 2 * 2 + 1 + 1)

/* ---- the libraries ---- */

typedef struct lib_t {
    const char *name;
    void (*init)(voodoo_t *);
    void (*triangle)(voodoo_t *, voodoo_params_t *, int);
    size_t (*size)(int);
    void *(*code)(voodoo_t *, voodoo_params_t *, int);
    long (*calls)(void);
    long (*registers_lost)(void);
    void (*seed)(uint64_t);
} lib_t;

static lib_t
load(const char *path)
{
    char  full[1024];
    void *h;
    lib_t l;

    snprintf(full, sizeof full, "%s%s", strchr(path, '/') ? "" : "./", path);
    h = dlopen(full, RTLD_NOW | RTLD_LOCAL);
    if (!h) {
        puts(dlerror());
        exit(2);
    }
    l = (lib_t) { path, dlsym(h, "lib_init"), dlsym(h, "lib_triangle"), dlsym(h, "lib_size"), dlsym(h, "lib_code"),
                  dlsym(h, "lib_calls"), dlsym(h, "lib_registers_lost"), dlsym(h, "lib_seed") };
    if (l.size(0) != sizeof(voodoo_t) || l.size(1) != sizeof(voodoo_params_t)) {
        printf("%s: built from a tree with another voodoo_t or voodoo_params_t\n", path);
        exit(2);
    }
    return l;
}

static double
now(void)
{
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return t.tv_sec * 1e9 + t.tv_nsec;
}

/* macOS: memory for generated code is either writable or executable; the libraries leave it writable after lib_init() */
static void
allow_execution(void)
{
#ifdef __APPLE__
    pthread_jit_write_protect_np(1);
#endif
}

/* ---- recorded scenes, written by record-scenes.patch ---- */

enum { REC_FRAMEBUFFER = 1, REC_TEXTURE, REC_TRIANGLE, REC_FILL };

typedef struct scene_header_t {
    uint32_t magic, params_size, type, dual_tmus, bilinear, dithersub, fb_mask, row_width, aux_row_width, col_tiled, aux_tiled,
        y_origin_swap, v_disp, trexInit1, tmuConfig, odd_even_mask, render_threads, initEnable, fbiInit1, fb_size, first_triangle, cards, unused[2];
} scene_header_t;

typedef struct record_t {
    uint32_t type, a, b;
    void    *data;
} record_t;

typedef struct scene_t {
    const char    *name;
    scene_header_t h;
    record_t      *rec;
    int            count;
    uint8_t       *fb;
} scene_t;

static scene_t
read_scene(const char *path)
{
    scene_t  s = { 0 };
    FILE    *f = fopen(path, "rb");
    uint32_t r[4];
    int      room = 0;

    s.name = strrchr(path, '/') ? strrchr(path, '/') + 1 : path;
    if (!f || fread(&s.h, 1, sizeof s.h, f) != sizeof s.h || s.h.magic != 0x56445651) {
        printf("%s: not a scene\n", path);
        exit(2);
    }
    if (s.h.params_size != sizeof(voodoo_params_t)) {
        printf("%s: recorded with another voodoo_params_t, record it again\n", path);
        exit(2);
    }
    while (fread(r, 1, sizeof r, f) == sizeof r) {
        void *data;

        if (r[3] > (16 << 20) || posix_memalign(&data, 128, r[3] + 64))
            exit(2);
        if (fread(data, 1, r[3], f) != r[3])
            break;
        if (r[0] == REC_FRAMEBUFFER) {
            s.fb = data;
            continue;
        }
        if (s.count == room)
            s.rec = realloc(s.rec, (room = room * 2 + 1024) * sizeof *s.rec);
        s.rec[s.count++] = (record_t) { r[0], r[1], r[2], data };
    }
    fclose(f);
    if (!s.fb) {
        printf("%s: no frame buffer in it\n", path);
        exit(2);
    }
    return s;
}

static void
free_scene(scene_t *s)
{
    for (int i = 0; i < s->count; i++)
        free(s->rec[i].data);
    free(s->rec);
    free(s->fb);
}

static voodoo_t *
make_card(lib_t *l, const scene_header_t *h)
{
    voodoo_t *v;

    if (posix_memalign((void **) &v, 128, sizeof *v))
        exit(2);
    memset(v, 0, sizeof *v);
    if (posix_memalign((void **) &v->fb_mem, 4096, FB_SIZE))
        exit(2);
    memset(v->fb_mem, 0, FB_SIZE);
    v->type              = h->type;
    v->dual_tmus         = h->dual_tmus;
    v->bilinear_enabled  = h->bilinear;
    v->dithersub_enabled = h->dithersub;
    v->fb_mask           = h->fb_mask;
    v->row_width         = h->row_width;
    v->aux_row_width     = h->aux_row_width;
    v->col_tiled         = h->col_tiled;
    v->aux_tiled         = h->aux_tiled;
    v->y_origin_swap     = h->y_origin_swap;
    v->v_disp            = h->v_disp;
    v->trexInit1[0]      = h->trexInit1;
    v->tmuConfig         = h->tmuConfig;
    v->odd_even_mask     = h->odd_even_mask;
    v->render_threads    = h->render_threads;
    v->initEnable        = h->initEnable;
    v->fbiInit1          = h->fbiInit1;
    v->use_recompiler    = !getenv("HARNESS_INTERPRETER");
    if (h->cards == 2) {
        v->set             = calloc(1, sizeof *v->set);
        v->set->nr_cards   = 2;
        v->set->voodoos[0] = v->set->voodoos[1] = v;
    }
    l->init(v);
    allow_execution();
    return v;
}

static int
is_sli(const voodoo_t *v)
{
    return v->set && (v->fbiInit1 & FBIINIT1_SLI_ENABLE);
}

/* voodoo_fastfill(), which is in another file of 86Box */
static void
fill(voodoo_t *v, const voodoo_params_t *p)
{
    int      sli = is_sli(v), low = p->clipLowY, high = p->clipHighY;
    uint32_t c   = p->color1;

    if (p->fbzMode & Y_FLIP) {
        int origin = v->type >= VOODOO_BANSHEE ? v->y_origin_swap + 1 : v->v_disp;

        high = origin - p->clipLowY;
        low  = origin - p->clipHighY;
    }
    for (int aux = 0; aux < 2; aux++) {
        int      tiled = aux ? v->aux_tiled : v->col_tiled;
        int      width = aux ? v->aux_row_width : v->row_width;
        uint32_t start = aux ? p->aux_offset : p->draw_offset;
        uint16_t value = aux ? p->zaColor & 0xffff : ((c >> 3) & 0x1f) | (((c >> 10) & 0x3f) << 5) | (((c >> 19) & 0x1f) << 11);

        if (!(p->fbzMode & (aux ? FBZ_DEPTH_WMASK : FBZ_RGB_WMASK)))
            continue;
        if (sli) {
            tiled = 0;
            width = v->row_width;
        }
        for (int y = low; y < high; y += 1 + sli)
            for (int x = p->clipLeft; x < p->clipRight; x++) {
                uint32_t at = tiled ? start + (y >> 5) * width + (y & 31) * 128 + ((x & 63) | ((x >> 6) * 2048)) * 2 : start + (y >> sli) * width + x * 2;

                *(uint16_t *) &v->fb_mem[at & v->fb_mask] = value;
            }
    }
}

/* Everything but a triangle. */
static void
apply(voodoo_t *v, record_t *r)
{
    if (r->type == REC_TEXTURE)
        v->texture_cache[r->a & 1][r->b & (TEX_CACHE_MAX - 1)].data = r->data;
    else if (r->type == REC_FILL) {
        v->row_width     = r->a;
        v->aux_row_width = r->b;
        fill(v, r->data);
    } else if (r->type == REC_TRIANGLE) { /* what goes with one */
        v->col_tiled     = r->a & 1;
        v->aux_tiled     = r->a >> 1;
        v->y_origin_swap = r->b;
    }
}

static void
draw(lib_t *l, voodoo_t *v, voodoo_params_t *p)
{
    for (int thread = 0; thread <= v->odd_even_mask; thread++)
        l->triangle(v, p, thread);
}

/* ---- modes: what a block of generated code is made for ---- */

#define KEY_WORDS 13
typedef struct mode_t_ {
    uint32_t key[KEY_WORDS];
    uint64_t triangles, pixels, different;
    double   ns[2];
} mode_info_t;

#define MODES (1 << 18)
static mode_info_t *mode;
static int          modes;

static void
make_key(const voodoo_t *v, const voodoo_params_t *p, uint32_t *k)
{
    const uint32_t mirror = LOD_TMIRROR_S | LOD_TMIRROR_T;

    k[0]  = p->sign ? -1 : 1;
    k[1]  = p->alphaMode;
    k[2]  = p->fbzMode;
    k[3]  = p->fogMode;
    k[4]  = p->fbzColorPath;
    k[5]  = p->textureMode[0];
    k[6]  = p->textureMode[1];
    k[7]  = p->tLOD[0] & mirror;
    k[8]  = p->tLOD[1] & mirror;
    k[9]  = (p->col_tiled ? 1 : 0) | (p->aux_tiled ? 2 : 0) | ((v->trexInit1[0] >> 16) & 4);
    k[10] = p->detail_max[0] | (p->detail_bias[0] << 8) | (p->detail_scale[0] << 14);
    k[11] = p->detail_max[1] | (p->detail_bias[1] << 8) | (p->detail_scale[1] << 14);
    k[12] = v->dual_tmus | (v->bilinear_enabled << 1);
}

static mode_info_t *
mode_of(const voodoo_t *v, const voodoo_params_t *p)
{
    uint32_t k[KEY_WORDS], hash = 2166136261u;

    if (!mode)
        mode = calloc(MODES, sizeof *mode);
    make_key(v, p, k);
    for (int i = 0; i < KEY_WORDS; i++)
        hash = (hash ^ k[i]) * 16777619u, hash ^= hash >> 15;
    for (uint32_t i = hash & (MODES - 1);; i = (i + 1) & (MODES - 1)) {
        if (!mode[i].key[0]) {
            if (modes > MODES / 2) { /* enough: put the rest together */
                static mode_info_t rest;
                return &rest;
            }
            modes++;
            memcpy(mode[i].key, k, sizeof k);
        }
        if (!memcmp(mode[i].key, k, sizeof k))
            return &mode[i];
    }
}

static int
by_differences_then_pixels(const void *a, const void *b)
{
    const mode_info_t *x = a, *y = b;

    if (x->different != y->different)
        return x->different < y->different ? 1 : -1;
    return x->pixels < y->pixels ? 1 : x->pixels > y->pixels ? -1 : 0;
}

/* After this mode_of() must not be used any more. */
static void
sort_modes(void)
{
    if (mode)
        qsort(mode, MODES, sizeof *mode, by_differences_then_pixels);
}

static void
print_key(const uint32_t *k)
{
    printf("direction %+d alphaMode %08x fbzMode %06x fogMode %02x fbzColorPath %07x textureMode %08x %08x mirror %x %x tiled %x units %d%s\n",
           (int) k[0], k[1], k[2], k[3], k[4], k[5], k[6], k[7] >> 28, k[8] >> 28, k[9] & 3, (k[12] & 1) + 1, k[12] & 2 ? "" : " (no bilinear)");
}

/* ---- comparing ---- */

static uint64_t all_pixels, different_triangles, different_pixels;

/* The part of the frame buffer the triangle can reach: comparing all 16 MB each time would take too long. */
static void
reachable(const voodoo_t *v, const voodoo_params_t *p, int64_t *from, int64_t *to)
{
    int top = (((int16_t) p->vertexAy) >> 4) - 2, bottom = (((int16_t) p->vertexCy) >> 4) + 2;

    if (p->fbzMode & Y_FLIP) {
        int origin = v->type >= VOODOO_BANSHEE ? v->y_origin_swap : v->v_disp - 1, t = top;

        top    = origin - bottom;
        bottom = origin - t;
    }
    if (is_sli(v)) {
        top    = top >> 1;
        bottom = (bottom >> 1) + 1;
    }
    *from = FB_SIZE;
    *to   = 0;
    for (int aux = 0; aux < 2; aux++) {
        int     tiled = aux ? p->aux_tiled : p->col_tiled;
        int64_t width = aux && tiled ? p->aux_row_width : p->row_width, start = aux ? p->aux_offset : p->draw_offset;
        int64_t low   = start + (tiled ? (top >> 5) : top) * width;
        int64_t high  = start + (tiled ? (bottom >> 5) + 1 : bottom + 1) * width + 8192;

        if (low < 0 || high > v->fb_mask) {
            low  = 0;
            high = FB_SIZE;
        }
        *from = low < *from ? low : *from;
        *to   = high > *to ? high : *to;
    }
}

static int64_t
end_of_memory(const voodoo_t *v)
{
    int64_t end = (int64_t) v->fb_mask + 1 + 0x80000; /* a line may run over the end */
    return end < FB_SIZE ? end : FB_SIZE;
}

/* Draws one triangle with both and compares; whole: all of the frame buffer. The second card then continues from the state of the first. */
static void
draw_and_compare(lib_t *A, lib_t *B, voodoo_t *a, voodoo_t *b, const voodoo_params_t *p, int whole)
{
    voodoo_params_t pa = *p, pb = *p;
    mode_info_t    *m      = mode_of(a, p);
    int             before = (int) a->fbiPixelsIn, pixels;
    int64_t         from = 0, to = end_of_memory(a);
    uint64_t        count = 0, first = 0;

    if (!whole)
        reachable(a, p, &from, &to);
    draw(A, a, &pa);
    draw(B, b, &pb);
    pixels = (int) a->fbiPixelsIn - before;
    m->triangles++;
    m->pixels += pixels;
    all_pixels += pixels;

    if (!memcmp(a->fb_mem + from, b->fb_mem + from, to - from) && a->fbiPixelsIn == b->fbiPixelsIn && a->fbiPixelsOut == b->fbiPixelsOut
        && a->fbiZFuncFail == b->fbiZFuncFail && a->fbiAFuncFail == b->fbiAFuncFail && a->fbiChromaFail == b->fbiChromaFail
        && !memcmp(a->dirty_line, b->dirty_line, sizeof a->dirty_line) && !memcmp(&pa, p, sizeof pa) && !memcmp(&pb, p, sizeof pb))
        return;

    for (int64_t i = 0; i < FB_SIZE; i += 2)
        if (*(uint16_t *) (a->fb_mem + i) != *(uint16_t *) (b->fb_mem + i) && !count++)
            first = i;
    m->different++;
    different_pixels += count;
    if (different_triangles++ < 3) {
        printf("DIFFERENT: %llu values in the frame buffer", (unsigned long long) count);
        if (count)
            printf(", the first at %llx: %04x %04x", (unsigned long long) first, *(uint16_t *) (a->fb_mem + first), *(uint16_t *) (b->fb_mem + first));
        printf("; pixels in %d %d, out %d %d; ", (int) a->fbiPixelsIn, (int) b->fbiPixelsIn, (int) a->fbiPixelsOut, (int) b->fbiPixelsOut);
        print_key(m->key);
    }
    memcpy(b->fb_mem, a->fb_mem, FB_SIZE);
    memcpy(b->dirty_line, a->dirty_line, sizeof a->dirty_line);
    b->fbiPixelsIn   = a->fbiPixelsIn;
    b->fbiPixelsOut  = a->fbiPixelsOut;
    b->fbiZFuncFail  = a->fbiZFuncFail;
    b->fbiAFuncFail  = a->fbiAFuncFail;
    b->fbiChromaFail = a->fbiChromaFail;
}

static int
verdict(lib_t *A, lib_t *B)
{
    int with = 0, bad = different_triangles || A->registers_lost() || B->registers_lost();

    sort_modes();
    for (int i = 0; i < modes && mode[i].different; i++)
        with++;
    for (int i = 0; i < with && i < 10; i++) {
        printf("  %llu of %llu different: ", (unsigned long long) mode[i].different, (unsigned long long) mode[i].triangles);
        print_key(mode[i].key);
    }
    printf("%s: %d modes, %llu pixels; different triangles %llu, pixels %llu, modes %d; ", bad ? "DIFFERENT" : "equal", modes,
           (unsigned long long) all_pixels, (unsigned long long) different_triangles, (unsigned long long) different_pixels, with);
    if (A->calls() < 0 || B->calls() < 0)
        puts("registers not checked");
    else
        printf("registers not kept %ld %ld in %ld calls\n", A->registers_lost(), B->registers_lost(), B->calls());
    return bad;
}

static int
compare_scenes(lib_t *A, lib_t *B, char **path)
{
    A->seed(0x1234567);
    B->seed(0x55aa1234567);
    for (; *path; path++) {
        scene_t   s = read_scene(*path);
        voodoo_t *a = make_card(A, &s.h), *b = make_card(B, &s.h);
        uint64_t  p0 = all_pixels, d0 = different_triangles;
        int       n = 0;

        memcpy(a->fb_mem, s.fb, 16 << 20);
        memcpy(b->fb_mem, s.fb, 16 << 20);
        for (int i = 0; i < s.count; i++) {
            apply(a, &s.rec[i]);
            apply(b, &s.rec[i]);
            if (s.rec[i].type == REC_TRIANGLE)
                draw_and_compare(A, B, a, b, s.rec[i].data, !(n++ & 1023));
        }
        printf("%s: triangles %d, pixels %llu, different triangles %llu, whole frame buffer %s\n", s.name, n, (unsigned long long) (all_pixels - p0),
               (unsigned long long) (different_triangles - d0), memcmp(a->fb_mem, b->fb_mem, FB_SIZE) ? "DIFFERENT" : "equal");
        different_triangles += memcmp(a->fb_mem, b->fb_mem, FB_SIZE) != 0;
        free(a->fb_mem);
        free(b->fb_mem);
        free_scene(&s);
    }
    return verdict(A, B);
}

#include "random.h"

/* ---- time ---- */

static int
time_scenes(lib_t *A, lib_t *B, int rounds, char **path)
{
    double   total[2] = { 0, 0 };
    uint64_t pixels   = 0;
    int      by_mode  = getenv("HARNESS_MODES") != 0;

    if (A->calls() >= 0 || B->calls() >= 0) {
        puts("the libraries with checks are not for times");
        return 2;
    }
    for (; *path; path++) {
        scene_t   s       = read_scene(*path);
        lib_t    *l[2]    = { A, B };
        voodoo_t *v[2]    = { make_card(A, &s.h), make_card(B, &s.h) };
        double    best[2] = { 1e30, 1e30 };
        uint64_t  px      = 0;

        /* A B B A A B B A...; the first run of each only warms up. Fills and texture changes are left out of the time. */
        for (int r = 0; r < 2 * rounds + 2; r++) {
            int       q     = (r ^ (r >> 1)) & 1;
            voodoo_t *c     = v[q];
            int       first = (int) c->fbiPixelsIn;
            double    other = 0, t0;

            memcpy(c->fb_mem, s.fb, 16 << 20);
            t0 = now();
            for (int i = 0; i < s.count; i++) {
                if (s.rec[i].type != REC_TRIANGLE) {
                    double t1 = now();
                    apply(c, &s.rec[i]);
                    other += now() - t1;
                } else if (by_mode) {
                    mode_info_t *m  = mode_of(c, s.rec[i].data);
                    int          p1 = (int) c->fbiPixelsIn;
                    double       t1 = now();

                    draw(l[q], c, s.rec[i].data);
                    if (r >= 2) {
                        m->ns[q] += now() - t1;
                        m->triangles += !q;
                        m->pixels += q ? 0 : (int) c->fbiPixelsIn - p1;
                    }
                } else
                    draw(l[q], c, s.rec[i].data);
            }
            t0 = now() - t0 - other;
            px = (int) c->fbiPixelsIn - first;
            if (r >= 2 && t0 < best[q])
                best[q] = t0;
        }
        if (!px)
            continue;
        printf("%-28s %10llu pixels, ns per pixel %6.2f -> %6.2f (%+.1f%%)\n", s.name, (unsigned long long) px, best[0] / px, best[1] / px, 100 * (best[1] / best[0] - 1));
        total[0] += best[0];
        total[1] += best[1];
        pixels += px;
        free(v[0]->fb_mem);
        free(v[1]->fb_mem);
        free_scene(&s);
    }
    if (by_mode) {
        uint64_t p = 0;
        double   t = 0;

        sort_modes();
        for (int i = 0; i < modes; i++) {
            p += mode[i].pixels;
            t += mode[i].ns[0];
        }
        for (int i = 0; i < modes && i < 12 && mode[i].pixels; i++) {
            printf("%5.1f%% of pixels %5.1f%% of time, %6.1f pixels a triangle, ns per pixel %6.2f -> %6.2f (%+.1f%%)  ", 100.0 * mode[i].pixels / p, 100 * mode[i].ns[0] / t,
                   (double) mode[i].pixels / mode[i].triangles, mode[i].ns[0] / mode[i].pixels, mode[i].ns[1] / mode[i].pixels, 100 * (mode[i].ns[1] / mode[i].ns[0] - 1));
            print_key(mode[i].key);
        }
    }
    if (pixels)
        printf("all: ns per pixel %.2f -> %.2f (%+.1f%%)\n", total[0] / pixels, total[1] / pixels, 100 * (total[1] / total[0] - 1));
    return 0;
}

/* ---- one mode ---- */

static void
count_modes(lib_t *l, scene_t *s)
{
    voodoo_t *v = make_card(l, &s->h);

    memcpy(v->fb_mem, s->fb, 16 << 20);
    for (int i = 0; i < s->count; i++) {
        int first = (int) v->fbiPixelsIn;

        apply(v, &s->rec[i]);
        if (s->rec[i].type != REC_TRIANGLE)
            continue;
        draw(l, v, s->rec[i].data);
        mode_of(v, s->rec[i].data)->triangles++;
        mode_of(v, s->rec[i].data)->pixels += (int) v->fbiPixelsIn - first;
    }
    free(v->fb_mem);
}

static int
print_modes(lib_t *l, char **path)
{
    uint64_t all = 0;

    for (; *path; path++) {
        scene_t s = read_scene(*path);
        count_modes(l, &s);
        free_scene(&s);
    }
    sort_modes();
    for (int i = 0; i < modes; i++)
        all += mode[i].pixels;
    for (int i = 0; i < modes && mode[i].pixels * 1000 >= all; i++) {
        printf("%3d: %5.1f%% of pixels, %7.1f pixels a triangle  ", i, 100.0 * mode[i].pixels / all, (double) mode[i].pixels / mode[i].triangles);
        print_key(mode[i].key);
    }
    return 0;
}

static int
one_mode(lib_t *l, const char *path, int number, const char *folder, double seconds)
{
    scene_t   s = read_scene(path);
    voodoo_t *v;
    uint32_t  want[KEY_WORDS], k[KEY_WORDS];
    uint64_t  pixels = 0;
    void     *done[2] = { 0, 0 };
    double    t0;

    count_modes(l, &s);
    sort_modes();
    if (number < 0 || number >= modes) {
        printf("the scene has %d modes\n", modes);
        return 2;
    }
    memcpy(want, mode[number].key, sizeof want);
    v  = make_card(l, &s.h);
    t0 = now();
    do {
        int first = (int) v->fbiPixelsIn;

        memcpy(v->fb_mem, s.fb, 16 << 20);
        for (int i = 0; i < s.count; i++) {
            apply(v, &s.rec[i]);
            if (s.rec[i].type != REC_TRIANGLE)
                continue;
            make_key(v, s.rec[i].data, k);
            if (!memcmp(k, want, sizeof k))
                draw(l, v, s.rec[i].data);
        }
        pixels += (unsigned) ((int) v->fbiPixelsIn - first);
    } while (now() - t0 < seconds * 1e9);
    printf("pixels %llu\n", (unsigned long long) pixels);
    for (int i = 0; i < s.count; i++) {
        apply(v, &s.rec[i]);
        if (s.rec[i].type != REC_TRIANGLE)
            continue;
        make_key(v, s.rec[i].data, k);
        if (memcmp(k, want, sizeof k))
            continue;
        for (int thread = 0; thread <= v->odd_even_mask && thread < 2; thread++) {
            void *code = l->code(v, s.rec[i].data, thread);
            char  name[1024];
            FILE *f;

            allow_execution();
            if (code == done[thread])
                continue;
            done[thread] = code;
            snprintf(name, sizeof name, "%s/code-%llx.bin", folder, (unsigned long long) (uintptr_t) code);
            f = fopen(name, "wb");
            if (!f || fwrite(code, 1, l->size(2), f) != l->size(2)) {
                printf("cannot write %s\n", name);
                return 2;
            }
            fclose(f);
            printf("block %llx ", (unsigned long long) (uintptr_t) code);
            print_key(k);
        }
        break;
    }
    return 0;
}

int
main(int argc, char **argv)
{
    const char *what = argc > 1 ? argv[1] : "";
    lib_t       A, B;

    setvbuf(stdout, NULL, _IOLBF, 0);
    if (!strcmp(what, "modes") && argc > 3) {
        A = load(argv[2]);
        return print_modes(&A, argv + 3);
    }
    if (!strcmp(what, "code") && argc > 5) {
        A = load(argv[2]);
        return one_mode(&A, argv[3], atoi(argv[4]), argv[5], argc > 6 ? atof(argv[6]) : 0);
    }
    if (argc > 4) {
        A = load(argv[2]);
        B = load(argv[3]);
        if (!strcmp(what, "compare"))
            return compare_scenes(&A, &B, argv + 4);
        if (!strcmp(what, "random") && argc > 5)
            return compare_random(&A, &B, strtoull(argv[4], NULL, 0), atol(argv[5]), argv + 6);
        if (!strcmp(what, "time") && argc > 5)
            return time_scenes(&A, &B, atoi(argv[4]), argv + 5);
    }
    fprintf(stderr, "usage: see the top of harness.c\n");
    return 2;
}
