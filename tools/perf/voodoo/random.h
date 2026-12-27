/* random.h: random triangles for harness.c. Three kinds: ordinary ones, textures whose mip level is near the border of two
   levels, and values at the edges of what the registers hold; one in five of each has a mode that keeps the whole pipeline
   busy. States whose result is not defined are left out, see defined(). */

static uint64_t random_state;

static uint64_t
rnd(void)
{
    random_state ^= random_state << 13;
    random_state ^= random_state >> 7;
    random_state ^= random_state << 17;
    return random_state * 0x2545F4914F6CDD1DULL;
}

/* 0..n-1 */
static int
R(int n)
{
    return (rnd() >> 33) % n;
}

/* 0..1 */
static double
U(void)
{
    return (rnd() >> 11) / 9007199254740992.0;
}

/* A step of up to +-scale, small ones as likely as large ones, sometimes 0. */
static int64_t
step(double scale)
{
    return R(12) ? (int64_t) ((U() * 2 - 1) * scale * pow(2, -12 * U())) : 0;
}

/* Any size up to 64 or 32 bits, either sign. */
static int64_t
any64(void)
{
    int64_t x = (int64_t) (rnd() >> (1 + R(63)));
    return R(2) ? x : -x;
}

static int32_t
any32(void)
{
    int32_t x = (int32_t) ((rnd() >> 33) >> R(31));
    return R(2) ? x : -x;
}

#define FIELD_W 400
#define FIELD_H 200

static void
random_modes(voodoo_params_t *p, int recorded)
{
    /* a recorded mode: usually as it is, or with one register changed */
    int      change = !recorded ? -1 : R(3) ? 99 : R(8);
    uint32_t r;

    if (change < 0 || change == 0 || change == 1) {
        p->alphaMode = (rnd() & 0xffffff) | ((uint32_t) (R(4) ? R(256) : 0) << 24);
        if (R(3)) /* alpha factors that exist */
            p->alphaMode = (p->alphaMode & ~0xff0000) | (R(2) << 18) | (R(2) << 22);
    }
    if (change < 0 || change == 2) {
        p->fbzMode = (rnd() & 0x1fffff) & ~(FBZ_CHROMAKEY | FBZ_STIPPLE | FBZ_ALPHA_MASK | Y_FLIP);
        if (R(4))
            p->fbzMode |= FBZ_RGB_WMASK;
        if (!R(6))
            p->fbzMode |= FBZ_CHROMAKEY;
        if (!R(6))
            p->fbzMode |= FBZ_STIPPLE;
        if (!R(6))
            p->fbzMode |= FBZ_ALPHA_MASK;
        if (!R(4))
            p->fbzMode |= Y_FLIP;
    }
    if (change < 0 || change == 3)
        p->fogMode = R(2) ? 0 : R(64);
    if (change < 0 || change == 4 || change == 5) {
        p->fbzColorPath = rnd() & 0x7ffffff & ~FBZCP_TEXTURE_ENABLED;
        if (R(5))
            p->fbzColorPath |= FBZCP_TEXTURE_ENABLED;
    }
    if (change < 0 || change == 6 || change == 7)
        for (int t = 0; t < 2; t++) {
            r = (rnd() & 0x7ffff0df) | (R(3) ? 6 : 0) | (R(4) ? 1 : 0); /* mostly bilinear and in perspective */
            if (R(3) && recorded)
                r = (r & 0xffc) | (p->textureMode[t] & ~0xffc);
            p->textureMode[t] = r;
        }
    if (R(5))
        p->fbzMode |= CLIPPING;
    else
        p->fbzMode &= ~CLIPPING;
}

static void
random_position(voodoo_params_t *p)
{
    int size = R(4) ? 60 : 380, cx = R(FIELD_W), cy = R(FIELD_H), right = 0;
    int x[3], y[3];

    /* anywhere on lines of up to 2048 pixels: only the clip limits or nothing stops these */
    if (!R(6))
        right = R(1600);
    for (int i = 0; i < 3; i++) {
        x[i] = (cx + R(size) - size / 2) * 16 + R(16);
        y[i] = (cy + R(size / 2) - size / 4) * 16 + R(16);
        if (y[i] < 0 || y[i] > FIELD_H * 16)
            y[i] = R(FIELD_H * 16);
        if (x[i] < 0 && !(p->fbzMode & CLIPPING))
            x[i] = R(FIELD_W * 16);
        x[i] += right * 16;
    }
    for (int i = 0; i < 2; i++)
        for (int j = 0; j < 2 - i; j++)
            if (y[j] > y[j + 1]) {
                int t    = y[j];
                y[j]     = y[j + 1];
                y[j + 1] = t;
                t        = x[j];
                x[j]     = x[j + 1];
                x[j + 1] = t;
            }
    p->vertexAx = x[0];
    p->vertexAy = y[0];
    p->vertexBx = x[1];
    p->vertexBy = y[1];
    p->vertexCx = x[2];
    p->vertexCy = y[2];
    p->sign     = x[1] < (y[2] != y[0] ? x[0] + (double) (x[2] - x[0]) * (y[1] - y[0]) / (y[2] - y[0]) : x[0]);
    if (!R(50))
        p->sign ^= 1;

    p->clipLeft  = R(4) ? 0 : R(right + FIELD_W);
    p->clipRight = R(4) ? 2048 : p->clipLeft + (R(3) ? R(FIELD_W) : R(10));
    p->clipLowY  = R(4) ? 0 : R(FIELD_H);
    p->clipHighY = R(4) ? FIELD_H : p->clipLowY + R(FIELD_H - p->clipLowY + 1);
}

static void
random_iterators(voodoo_params_t *p)
{
    uint32_t *start[5] = { &p->startR, &p->startG, &p->startB, &p->startA, &p->startZ };
    int32_t  *dx[5]    = { &p->dRdX, &p->dGdX, &p->dBdX, &p->dAdX, &p->dZdX };
    int32_t  *dy[5]    = { &p->dRdY, &p->dGdY, &p->dBdY, &p->dAdY, &p->dZdY };

    for (int i = 0; i < 5; i++) {
        double full = (i == 4 ? 65536.0 : 256.0) * 4096;

        *start[i] = (uint32_t) (int32_t) ((U() * 1.5 - .25) * full); /* some outside of the range */
        *dx[i]    = step(full / 30);
        *dy[i]    = step(full / 30);
    }
    p->startW = (int64_t) (U() * 4294967296.0 * pow(2, -R(16)));
    if (!R(20))
        p->startW = -p->startW;
    if (!R(20))
        p->startW <<= R(17);
    p->dWdX = step(p->startW / 50.0);
    p->dWdY = step(p->startW / 50.0);
    for (int t = 0; t < 2; t++) {
        double w = pow(2, 32 - 10 * U()) * (R(30) ? 1 : -1), size = pow(2, R(12));

        p->tmu[t].startW = (int64_t) w;
        p->tmu[t].startS = (int64_t) ((U() - .3) * size * w);
        p->tmu[t].startT = (int64_t) ((U() - .3) * size * w);
        p->tmu[t].dWdX   = step(w / (R(10) ? 200 : 8));
        p->tmu[t].dWdY   = step(w / 200);
        p->tmu[t].dSdX   = step(w * 8);
        p->tmu[t].dTdX   = step(w * 8);
        p->tmu[t].dSdY   = step(w * 8);
        p->tmu[t].dTdY   = step(w * 8);
        if (!R(40))
            p->tmu[t].startW = p->tmu[t].dWdX = p->tmu[t].dWdY = 0;
    }
}

static void
random_colors(voodoo_params_t *p)
{
    uint32_t fog = rnd();

    p->color0  = rnd();
    p->color1  = rnd();
    p->zaColor = R(3) ? rnd() : rnd() & 0xffff00ff;
    p->stipple = rnd();
    memcpy(&p->fogColor, &fog, 4);
    for (int i = 0; i < 64; i++) {
        int most = 4 * (255 - (p->fogTable[i].fog = R(256))); /* the sum has to stay below 256, see defined() */

        p->fogTable[i].dfog = R((most < 255 ? most : 255) + 1);
    }
    p->chromaKey   = R(3) ? rnd() & 0xffffff : p->color1 & 0xffffff;
    p->chromaKey_r = (p->chromaKey >> 16) & 255;
    p->chromaKey_g = (p->chromaKey >> 8) & 255;
    p->chromaKey_b = p->chromaKey & 255;
}

/* Sizes and stored levels as voodoo_recalc_tex*() make them. */
static void
random_textures(voodoo_params_t *p)
{
    for (int t = 0; t < 2; t++) {
        int      aspect = R(4), wide = R(2), split = R(2), odd = R(2);
        int      w = wide ? 256 : 256 >> aspect, h = wide ? 256 >> aspect : 256;
        int      level = split && odd;
        uint32_t lod_min = R(3) ? 0 : R(33), lod_max = R(3) ? 32 : lod_min + R(33 - lod_min);

        p->tLOD[t] = lod_min | (lod_max << 6) | ((R(3) ? 0 : R(64)) << 12) | (R(5) ? 0 : LOD_TMIRROR_S) | (R(5) ? 0 : LOD_TMIRROR_T);
        if (!R(12)) /* limits a program should not set */
            p->tLOD[t] = (p->tLOD[t] & ~0xfff) | R(4096);
        for (int l = 0; l <= LOD_MAX + 1; l++) {
            int stored = level > 8 ? 8 : level;

            p->tex_w_mask[t][l] = ((w >> stored) ? (w >> stored) : 1) - 1;
            p->tex_h_mask[t][l] = ((h >> stored) ? (h >> stored) : 1) - 1;
            p->tex_lod[t][l]    = stored;
            p->tex_shift[t][l]  = 8 - stored;
            if ((!split || (l & 1) == odd) && (!odd || l))
                level += split ? 2 : 1;
        }
        p->tex_entry[t]    = R(12);
        p->detail_max[t]   = R(256);
        p->detail_bias[t]  = R(64);
        p->detail_scale[t] = R(8);
    }
}

/* A flat textured surface seen in perspective, one pixel as large as the texels of some level, give or take 3%. */
static void
near_level_border(voodoo_params_t *p)
{
    for (int t = 0; t < 2; t++) {
        double w = R(3) ? pow(2, 20 + 12 * U()) : pow(2, 42 * U()), far = pow(2, 20 * U());
        double s = (U() * 2 - 1) * far, q = (U() * 2 - 1) * far, dw = w * pow(2, -4 - 12 * U());
        double a1 = U() * 6.2831853, a2 = U() * 6.2831853, f1 = R(2) ? 1 : U(), f2 = R(2) ? 1 : U(), texels;
        int    bias = (p->tLOD[t] >> 12) & 63;

        if (bias & 32)
            bias -= 64;
        texels = pow(2, 1 + R(8) - bias / 4.0 + (U() - .5) * .08);
        if (fabs(s * w) > 2e18 || fabs(q * w) > 2e18) {
            s /= 4096;
            q /= 4096;
        }
        p->tmu[t].startW = (int64_t) w;
        p->tmu[t].dWdX   = R(5) ? (int64_t) ((U() * 2 - 1) * dw) : 0;
        p->tmu[t].dWdY   = R(5) ? (int64_t) ((U() * 2 - 1) * dw) : 0;
        p->tmu[t].startS = (int64_t) (s * w);
        p->tmu[t].startT = (int64_t) (q * w);
        p->tmu[t].dSdX   = (int64_t) (texels * f1 * cos(a1) * w + s * p->tmu[t].dWdX);
        p->tmu[t].dTdX   = (int64_t) (texels * f1 * sin(a1) * w + q * p->tmu[t].dWdX);
        p->tmu[t].dSdY   = (int64_t) (texels * f2 * cos(a2) * w + s * p->tmu[t].dWdY);
        p->tmu[t].dTdY   = (int64_t) (texels * f2 * sin(a2) * w + q * p->tmu[t].dWdY);
        p->textureMode[t] |= TEXTUREMODE_TPERSP_ST;
        if (R(4))
            p->tLOD[t] = (p->tLOD[t] & ~0xfff) | (32 << 6);
    }
    if (R(8))
        p->fbzColorPath |= FBZCP_TEXTURE_ENABLED;
    if (R(8))
        p->fbzMode |= FBZ_RGB_WMASK;
    if (R(3)) /* let the pixels be seen */
        p->fbzMode &= ~(FBZ_DEPTH_ENABLE | FBZ_CHROMAKEY | FBZ_STIPPLE);
}

/* W at the places where depth, division and logarithm change: near powers of two, 1/65536, 1 and 65536, and 0. */
static int64_t
edge_w(void)
{
    int64_t w;

    switch (R(5)) {
        case 0:
            w = (3LL << R(50) >> 1) + R(3) - 1;
            break;
        case 1:
            w = (1LL << 32) + (int64_t) (R(4097) - 2048) * (1 << R(22));
            break;
        case 2:
            w = (1LL << 16) + R(64) - 32;
            break;
        case 3:
            w = R(3) ? (1LL << 48) + R(5) - 2 : any64();
            break;
        default:
            w = (1LL << R(50)) + R(5) - 2;
            break;
    }
    return R(30) ? R(8) ? w : -w : 0;
}

static void
extreme_values(voodoo_params_t *p)
{
    if (!R(3)) {
        int32_t *q[15] = { (int32_t *) &p->startR, (int32_t *) &p->startG, (int32_t *) &p->startB, (int32_t *) &p->startA, (int32_t *) &p->startZ,
                           &p->dRdX, &p->dGdX, &p->dBdX, &p->dAdX, &p->dZdX, &p->dRdY, &p->dGdY, &p->dBdY, &p->dAdY, &p->dZdY };
        for (int i = 0; i < 15; i++)
            if (R(3))
                *q[i] = any32();
    } else if (!R(3)) { /* just below and above the largest value */
        p->startA = (R(3) + 254) << 12;
        p->dAdX   = R(4096);
        p->startZ = R(2) ? 0x0ffff000 : 0;
        p->dZdX   = R(8192) - 4096;
    }
    if (R(2)) {
        p->startW = edge_w();
        p->dWdX   = R(2) ? R(7) - 3 : any64() >> R(20);
        p->dWdY   = R(2) ? R(7) - 3 : any64() >> R(20);
    }
    for (int t = 0; t < 2; t++) {
        int64_t *q[8] = { &p->tmu[t].startS, &p->tmu[t].startT, &p->tmu[t].dSdX, &p->tmu[t].dTdX, &p->tmu[t].dWdX, &p->tmu[t].dSdY, &p->tmu[t].dTdY, &p->tmu[t].dWdY };

        if (R(2)) {
            p->tmu[t].startW = edge_w();
            p->tmu[t].dWdX   = R(7) - 3;
            p->tmu[t].dWdY   = R(7) - 3;
        }
        if (!R(3))
            for (int i = 0; i < 8; i++)
                if (R(2))
                    *q[i] = any64() >> (i > 1 ? R(24) : 0);
        if (!R(8))
            p->tmu[t].startS = p->tmu[t].dSdX = p->tmu[t].dSdY = 0;
    }
}

/* Games have the same W in both texture units, and the code generator uses that; sometimes only nearly the same. */
static void
relate_w(voodoo_params_t *p)
{
    int k = R(12);

    if (k > 8)
        return;
    p->tmu[1].startW = p->tmu[0].startW;
    p->tmu[1].dWdX   = p->tmu[0].dWdX;
    p->tmu[1].dWdY   = p->tmu[0].dWdY;
    if (k == 0) {
        p->tmu[1].dWdY += (p->tmu[0].startW >> (3 + R(6))) + 1;
        p->vertexAy = (p->vertexAy & ~15) | 8;
    } else if (k == 1)
        p->tmu[1].dWdX += 1 + R(5);
    else if (k == 2)
        p->tmu[1].startW += R(2) ? 1 + R(5) : (int64_t) (1 + R(3)) << 32;
}

/* Most steps of the pipeline at work together: the generator runs out of registers for its constants and takes other paths. */
static void
busy_mode(voodoo_params_t *p)
{
#define MOSTLY(field, clear, set) \
    if (R(10))                    \
    p->field = (p->field & ~(uint32_t) (clear)) | (uint32_t) (set)
    MOSTLY(fbzMode, FBZ_CHROMAKEY | FBZ_STIPPLE | FBZ_ALPHA_MASK, 0);
    MOSTLY(fbzMode, 0, FBZ_W_BUFFER | FBZ_DITHER | FBZ_RGB_WMASK);
    MOSTLY(fbzMode, FBZ_ALPHA_ENABLE, FBZ_DEPTH_WMASK | FBZ_DEPTH_BIAS);
    MOSTLY(fbzMode, 7 << 5, FBZ_DEPTH_ENABLE | ((1 + R(7)) << 5));
    MOSTLY(fbzColorPath, 3, FBZCP_TEXTURE_ENABLED | 2);            /* color1, combined with the colour of the triangle */
    MOSTLY(fbzColorPath, (1 << 8) | (3 << 5), (1 << 7) | (1 << 9) | (2 << 5) | (1 << 18));
    MOSTLY(fogMode, FOG_CONSTANT, FOG_ENABLE);
    MOSTLY(alphaMode, 0xff01, (1 << 4) | (R(4) << 8));             /* blend, no alpha test */
    MOSTLY(textureMode[0], 0, 7);
    MOSTLY(textureMode[1], 0, 7);
#undef MOSTLY
    if (R(3))
        p->startW = (int64_t) (rnd() >> (16 + R(40)));
}

/* Colour in the first 2 MB, depth or alpha in the second: they never overlap. */
#define AUX_PLANE 0x200000
#define PLANE     0x200000

static void
random_planes(const voodoo_t *v, voodoo_params_t *p)
{
    p->col_tiled     = !is_sli(v) && !R(3);
    p->aux_tiled     = !is_sli(v) && (p->col_tiled ? R(5) != 0 : !R(6));
    p->row_width     = p->col_tiled ? (p->aux_tiled ? 8 * 4096 : 4096) : R(3) ? 1024 : 4096;
    p->aux_row_width = 8 * 4096;
    p->draw_offset   = R(4) ? 0x10000 : R(1 << 19) * 2;
    p->aux_offset    = AUX_PLANE + (R(4) ? 0 : R(1 << 19) * 2);
    p->front_offset  = R(2) ? p->draw_offset : p->draw_offset + 0x10000;
}

/* 0: the result depends on what a register or the memory behind a table happens to hold, in today's code too. Such modes
   are changed or left out: factor selections 6 and 7 of the texture units; a fog table whose sum goes over 255 (random_colors());
   values over 255 in an alpha plane (compare_random()); on ARM64 an alpha plane written with neither alpha test nor
   blending, and a texture colour selected with texturing off. */
static int
defined(voodoo_params_t *p)
{
    for (int t = 0; t < 2; t++)
        for (int shift = 14; shift <= 23; shift += 9)
            if (((p->textureMode[t] >> shift) & 7) > 5)
                p->textureMode[t] ^= 4u << shift;
#ifdef __aarch64__
    if (!(p->alphaMode & 0x11) && (p->fbzMode & FBZ_DEPTH_WMASK) && (p->fbzMode & FBZ_ALPHA_ENABLE))
        return 0;
    if (!(p->fbzColorPath & FBZCP_TEXTURE_ENABLED) && ((p->fbzColorPath & 3) == 1 || ((p->fbzColorPath >> 10) & 7) == 5))
        return 0;
#endif
    return 1;
}

static int
compare_random(lib_t *A, lib_t *B, uint64_t seed, long count, char **path)
{
    static const struct {
        int type, two_units, bilinear, dithersub, test_output, sli, slave;
    } kind[12] = {
        { VOODOO_1, 0, 1, 1, 0, 0, 0 }, { VOODOO_1, 0, 1, 0, 0, 0, 0 }, { VOODOO_2, 1, 1, 1, 0, 0, 0 }, { VOODOO_2, 1, 1, 0, 0, 0, 0 },
        { VOODOO_2, 0, 0, 1, 0, 0, 0 }, { VOODOO_2, 1, 1, 1, 0, 1, 0 }, { VOODOO_2, 1, 1, 0, 0, 1, 1 }, { VOODOO_3, 1, 1, 1, 0, 0, 0 },
        { VOODOO_3, 1, 1, 0, 0, 0, 0 }, { VOODOO_3, 1, 0, 1, 0, 0, 0 }, { VOODOO_3, 0, 1, 1, 0, 0, 0 }, { VOODOO_3, 1, 1, 0, 1, 0, 0 }
    };
    voodoo_params_t *recorded = NULL;
    uint32_t       (*key)[KEY_WORDS] = NULL;
    voodoo_t        *a[12], *b[12], none = { 0 };
    uint32_t        *texture[24];
    int              known = 0;
    long             skipped = 0;
    double           t0;

    A->seed(seed * 2 + 0x1234567); /* other garbage in the registers of each */
    B->seed(seed * 2 + 0x55aa1234567);

    for (; *path; path++) { /* one triangle of every mode */
        scene_t s = read_scene(*path);

        for (int i = 0; i < s.count; i++) {
            uint32_t k[KEY_WORDS];
            int      j;

            if (s.rec[i].type != REC_TRIANGLE)
                continue;
            make_key(&none, s.rec[i].data, k);
            for (j = 0; j < known && memcmp(key[j], k, sizeof k); j++)
                ;
            if (j < known)
                continue;
            recorded = realloc(recorded, (known + 1) * sizeof *recorded);
            key      = realloc(key, (known + 1) * sizeof *key);
            memcpy(key[known], k, sizeof k);
            memcpy(&recorded[known++], s.rec[i].data, sizeof *recorded);
        }
        free_scene(&s);
    }
    free(key);

    random_state = seed * 0x9E3779B97F4A7C15ULL | 1;
    for (int i = 0; i < 24; i++) { /* alpha: anything, all opaque, or opaque and transparent */
        const int n = TEXELS * 2 + 256;

        texture[i] = malloc(n * 4);
        for (int j = 0; j < n; j++) {
            uint32_t r = rnd();

            texture[i][j] = i % 3 == 0 ? r : i % 3 == 1 ? r | 0xff000000 : (r & 0xffffff) | ((r >> 24) & 1 ? 0xff000000 : 0);
        }
    }
    for (int i = 0; i < 12; i++) {
        scene_header_t h = { .type = kind[i].type, .dual_tmus = kind[i].two_units, .bilinear = kind[i].bilinear, .dithersub = kind[i].dithersub,
                             .fb_mask = (4 << 20) - 1, .row_width = 1024, .aux_row_width = 8 * 4096, .y_origin_swap = FIELD_H - 1, .v_disp = FIELD_H,
                             .trexInit1 = kind[i].test_output << 18, .tmuConfig = 0x9a123456, .odd_even_mask = 1, .render_threads = 2,
                             .initEnable = kind[i].slave ? INITENABLE_SLI_MASTER_SLAVE : 0, .fbiInit1 = kind[i].sli ? FBIINIT1_SLI_ENABLE : 0,
                             .cards = kind[i].sli ? 2 : 1 };

        a[i] = make_card(A, &h);
        b[i] = make_card(B, &h);
        for (int t = 0; t < 2; t++)
            for (int e = 0; e < 12; e++)
                a[i]->texture_cache[t][e].data = b[i]->texture_cache[t][e].data = texture[t * 12 + e];
        for (int j = 0; j < (5 << 20) / 8; j++)
            ((uint64_t *) a[i]->fb_mem)[j] = rnd();
        memcpy(b[i]->fb_mem, a[i]->fb_mem, 5 << 20);
    }

    t0 = now();
    for (long i = 0; i < count; i++) {
        int              c    = R(12);
        voodoo_t        *va   = a[c], *vb = b[c];
        int              from = known && R(3) ? R(known) : -1;
        voodoo_params_t  p;

        if (from >= 0)
            p = recorded[from];
        else
            memset(&p, 0, sizeof p);
        random_modes(&p, from >= 0);
        random_position(&p);
        random_iterators(&p);
        random_colors(&p);
        random_textures(&p);
        switch (R(3)) {
            case 0:
                near_level_border(&p);
                break;
            case 1:
                extreme_values(&p);
                break;
            default:
                break;
        }
        if (!R(5))
            busy_mode(&p);
        relate_w(&p);
        random_planes(va, &p);
        if (!defined(&p)) {
            skipped++;
            continue;
        }
        va->odd_even_mask       = vb->odd_even_mask       = R(3) ? 1 : R(2) ? 3 : 0; /* 2, 4 or 1 render threads */
        va->render_threads      = vb->render_threads      = va->odd_even_mask + 1;
        va->col_tiled           = vb->col_tiled           = p.col_tiled;
        va->aux_tiled           = vb->aux_tiled           = p.aux_tiled;
        va->params.draw_offset  = vb->params.draw_offset  = p.draw_offset;
        va->params.front_offset = vb->params.front_offset = p.front_offset;
        if (!R(200))
            for (int j = AUX_PLANE / 8; j < (AUX_PLANE + PLANE) / 8; j++)
                ((uint64_t *) va->fb_mem)[j] = ((uint64_t *) vb->fb_mem)[j] = rnd();
        if (p.fbzMode & FBZ_ALPHA_ENABLE) /* an alpha plane holds bytes */
            for (int j = AUX_PLANE / 2; j < (AUX_PLANE + PLANE) / 2; j++) {
                ((uint16_t *) va->fb_mem)[j] &= 0xff;
                ((uint16_t *) vb->fb_mem)[j] &= 0xff;
            }
        for (int n = 1 + R(3); n; n--) { /* the same mode again, with the code already made */
            draw_and_compare(A, B, va, vb, &p, 1);
            p.startZ += rnd() & 0xffffff;
            relate_w(&p);
        }
    }
    printf("%ld states, %ld left out, %d modes from scenes, %.0f s\n", count, skipped, known, (now() - t0) / 1e9);
    return verdict(A, B);
}
