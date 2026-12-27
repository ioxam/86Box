/* check-tune.c: is a recording of the suite's background music complete?   cc -O2 -o check-tune check-tune.c -lm
   check-tune <recording.raw, 16-bit stereo> <sample rate>

   The tune (win98suite, --opt bgaudio.wav=1) plays two notes that change every second, and their phase follows the clock of the
   tune. So a piece that is missing or played twice moves both phases at once.
   Tested: finds a piece of 5 ms left out or 20 ms played twice, and half a second of silence; not a hole of 3 ms.
   Reads the raw files of sound-gaps.patch, or a WAV of the suite's --audio (its header is a click before the music). */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>

static const double note[7] = { 220.0, 246.9, 261.6, 293.7, 329.6, 349.2, 392.0 };
static float *x;    /* the left channel */
static long   n;
static double rate;

/* Loudness of a frequency in w samples from i on; *phase is measured against a clock that starts at t0 seconds. */
static double
level(long i, int w, double f, double t0, double *phase)
{
    double re = 0.0, im = 0.0;

    for (int c = 0; c < w; c++) {
        const double h = 0.5 - 0.5 * cos(2 * M_PI * (c + 0.5) / w);
        const double a = 2 * M_PI * f * ((i + c) / rate - t0);
        re += h * x[i + c] * cos(a);
        im -= h * x[i + c] * sin(a);
    }
    if (phase)
        *phase = atan2(im, re);
    return 4 * sqrt(re * re + im * im) / w;
}

static double
rms(long i, int w)
{
    double e = 0.0;

    for (int c = 0; c < w; c++)
        e += x[i + c] * x[i + c];
    return sqrt(e / w);
}

static double wrap(double p) { return p - 2 * M_PI * floor(p / (2 * M_PI) + 0.5); }

int
main(int argc, char **argv)
{
    FILE *f = (argc == 3) ? fopen(argv[1], "rb") : NULL;
    short s[2];

    if (!f) {
        fprintf(stderr, "check-tune <recording.raw, 16-bit stereo> <sample rate>\n");
        return 2;
    }
    rate = atof(argv[2]);
    fseek(f, 0, SEEK_END);
    x = malloc((ftell(f) / 4 + 1) * sizeof(float));
    rewind(f);
    while (fread(s, 4, 1, f) == 1)
        x[n++] = s[0];

    /* Which note is played in every tenth of a second? */
    const int  W     = (int) (rate * 0.1);
    const long tenth = n / W;
    int       *which = malloc((tenth + 1) * sizeof(int));
    long       first = -1, last = -1;
    for (long k = 0; k < tenth; k++) {
        double best = 0.0;
        which[k] = -1;
        for (int q = 0; rms(k * W, W) >= 100.0 && q < 7; q++) {
            const double a = level(k * W, W, note[q], 0.0, NULL);
            if (a > best) {
                best     = a;
                which[k] = q;
            }
        }
        if (which[k] >= 0) {
            first = (first < 0) ? k : first;
            last  = k;
        }
    }
    if (first < 0 || last - first < 100) {
        puts("less than 10 s of music found");
        return 1;
    }

    /* When did the tune start? The start with which most notes are right, then the one with which the phase stands still. */
    double start = 0.0, least = 1e9;
    int    most  = -1;
    for (double o = first * 0.1 - 12; o < first * 0.1 + 0.5; o += 0.02) {
        int good = 0;
        for (long k = first; k <= last && k < first + 600; k++) {
            const double t = (k + 0.5) * 0.1 - o;
            good += t >= 0 && which[k] == (long) t % 7;
        }
        if (good > most) {
            most  = good;
            start = o;
        }
    }
    const int    w      = (int) (rate * 0.05);
    const double coarse = start;
    for (double o = coarse - 0.12; o < coarse + 0.12; o += 0.004) {
        const double from = first * 0.1 - o;
        double       bad  = 0.0;
        for (int q = 5; q < 45; q++) {
            const long   sec = (long) (from > 0 ? ceil(from) : 0) + q;
            const double fn  = note[sec % 7];
            double       a, b;
            if ((o + sec + 1) * rate + w > n)
                break;
            const double la = level((long) ((o + sec + 0.03) * rate), w, fn, 0.0, &a);
            const double lb = level((long) ((o + sec + 0.92) * rate), w, fn, 0.0, &b);
            bad += fabs(wrap(b - a)) - (la + lb) / 2000;
        }
        if (bad < least) {
            least = bad;
            start = o;
        }
    }
    printf("music from %.1f to %.1f s, the tune started at %.2f s\n", first * 0.1, (last + 1) * 0.1, start);

    /* Follow both notes, 80 windows a second, leaving out the change of notes. */
    const double hop = rate * 0.0125;
    double       pa = 0, pb = 0, quiet = -1, silence = 0, checked = 0;
    long         before = -1;
    int          jumps = 0;
    for (double at = (first + 3) * 0.1 * rate; at + w < (last - 3) * 0.1 * rate; at += hop) {
        const long   i   = (long) at;
        const double t   = (i + w / 2) / rate - start;
        const long   sec = (long) floor(t);
        const double in  = t - sec;
        double       a, b;

        if (rms(i, w) < 60.0) {
            quiet  = (quiet < 0) ? i / rate : quiet;
            before = -1;
            continue;
        }
        if (quiet >= 0) {
            printf("  %.2f s: silence for %.2f s\n", quiet, i / rate - quiet);
            silence += i / rate - quiet;
            quiet = -1;
        }
        if (sec < 0 || in < 0.08 || in > 0.92 || level(i, w, note[sec % 7], start, &a) < 100.0) {
            before = -1;
            continue;
        }
        level(i, w, 1.5 * note[(sec * 3 + 2) % 7], start, &b);
        checked += hop / rate;
        if (before == sec && (fabs(wrap(a - pa)) > 0.12 || fabs(wrap(b - pb)) > 0.18)) {
            if (jumps++ < 40)
                printf("  %.2f s: the notes jump\n", (i + w / 2) / rate);
        }
        pa     = a;
        pb     = b;
        before = sec;
    }
    printf("%.0f s checked: silence %.2f s, %d windows with a jump (one fault gives up to 5)\n", checked, silence, jumps);
    return silence > 0 || jumps > 0;
}
