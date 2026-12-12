// Run the firmware's pitch pipeline on recordings.
//
//   ./build/analyze data/E2_take1.txt            one line per analysis window, then a per-pluck summary
//   ./build/analyze my_capture.txt G3            (string from the file name, or given explicitly)
//   ./build/analyze --sweep data/*.txt           try gate / YIN threshold / confidence combinations
//
// Same window, hop and analyze_window() as tuner_task, so what you see here is what the tuner would see.
// For --sweep, name recordings of background noise (no pluck: motor running, display updating, hum)
// <NOTE>_noise_*.txt; any valid reading in them counts as a false reading.
#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "analysis.h"
#include "recording.h"
#include "window.h"

#define STABLE_CENTS 1.0f   // a pluck has settled once readings stay within this of its final pitch
#define STABLE_RUN   4      // ... for this many readings in a row

typedef struct {
    float t;        // time at the end of the window, s
    float rms;
    float conf;
    float cents;
    float freq;
    bool found;     // YIN found a pitch (before the gate and confidence cutoff)
} win_t;

typedef struct {
    float start_s;      // first window above the gate
    float valid_frac;   // valid readings / windows above the gate
    float sustain_s;    // first window above the gate → last valid reading
    float settle_s;     // first window above the gate → readings stay within STABLE_CENTS of the final pitch
    float final_cents;  // median of the second half of the valid readings
    float mad;          // median absolute deviation after settling
    int valid;
} pluck_t;

// ---------------------------------------------------------------- helpers

static int cmp_float(const void *a, const void *b)
{
    float x = *(const float *)a, y = *(const float *)b;
    return (x > y) - (x < y);
}

static float median(float *v, int n)
{
    if (n == 0) return NAN;
    qsort(v, n, sizeof *v, cmp_float);
    return n % 2 ? v[n / 2] : 0.5f * (v[n / 2 - 1] + v[n / 2]);
}

static string_id_t note_from_text(const char *s)
{
    for (int i = 0; i < NUM_STRINGS; i++) {
        if (strcmp(s, NOTE_NAME[i]) == 0) return (string_id_t)i;
    }
    return NUM_STRINGS;
}

static bool is_noise_file(const char *path)
{
    char lower[512];
    size_t n = strlen(path);
    if (n >= sizeof lower) n = sizeof lower - 1;
    for (size_t i = 0; i < n; i++) lower[i] = (char)tolower((unsigned char)path[i]);
    lower[n] = '\0';
    return strstr(lower, "noise") != NULL;
}

// Analyze every window with no gate and no confidence cutoff; those are applied afterwards.
static int run_windows(const recording_t *rec, string_id_t target, float yin_threshold, win_t **out)
{
    static window_t w;
    static float x[WINDOW_SIZE];
    analysis_params_t open = {0.0f, yin_threshold, 0.0f};
    int cap = rec->count / WINDOW_HOP + 2, n = 0;
    *out = malloc(sizeof(win_t) * cap);
    window_reset(&w);
    for (int i = 0; i < rec->count; i++) {
        float sample = raw_to_sample(rec->raw[i]);
        window_push(&w, &sample, 1);
        if (!window_ready(&w)) continue;
        window_copy(&w, x);
        reading_t r = analyze_window_with(x, target, &open);
        (*out)[n++] = (win_t){(float)(i + 1) / SAMPLE_RATE_HZ, r.rms, r.confidence, r.cents, r.freq, r.valid};
    }
    return n;
}

static bool is_valid(const win_t *w, float gate, float min_conf)
{
    return w->rms >= gate && w->found && w->conf >= min_conf;
}

// Split the windows into plucks (runs above the gate) and summarize each.
static int find_plucks(const win_t *w, int n, float gate, float min_conf, pluck_t *plucks, int max)
{
    int count = 0;
    for (int i = 0; i < n && count < max;) {
        if (w[i].rms < gate) { i++; continue; }
        int start = i;
        while (i < n && w[i].rms >= gate) i++;
        int end = i;  // exclusive
        if (end - start < 3) continue;  // a blip, not a pluck

        float *vals = malloc(sizeof(float) * (end - start));
        int *idx = malloc(sizeof(int) * (end - start));
        int nv = 0;
        for (int k = start; k < end; k++) {
            if (is_valid(&w[k], gate, min_conf)) { idx[nv] = k; vals[nv++] = w[k].cents; }
        }
        pluck_t p = {w[start].t, (float)nv / (end - start), 0, NAN, NAN, NAN, nv};
        if (nv > 0) {
            p.sustain_s = w[idx[nv - 1]].t - w[start].t;
            float *tail = malloc(sizeof(float) * nv);
            int nt = 0;
            for (int k = nv / 2; k < nv; k++) tail[nt++] = vals[k];
            p.final_cents = median(tail, nt);
            for (int k = 0; k + STABLE_RUN <= nv; k++) {  // first run of STABLE_RUN readings near the final pitch
                bool ok = true;
                for (int j = 0; j < STABLE_RUN; j++) ok &= fabsf(vals[k + j] - p.final_cents) <= STABLE_CENTS;
                if (ok) { p.settle_s = w[idx[k]].t - w[start].t; break; }
            }
            nt = 0;
            for (int k = 0; k < nv; k++)
                if (!isnan(p.settle_s) && w[idx[k]].t - w[start].t >= p.settle_s)
                    tail[nt++] = fabsf(vals[k] - p.final_cents);
            p.mad = median(tail, nt);
            free(tail);
        }
        free(vals);
        free(idx);
        plucks[count++] = p;
    }
    return count;
}

// ---------------------------------------------------------------- one file, window by window

static int show_file(const char *path, const char *note)
{
    string_id_t target = note ? note_from_text(note) : recording_string_from_name(path);
    if (target == NUM_STRINGS) {
        fprintf(stderr, "which string? name the file E2_... or pass the note\n");
        return 2;
    }
    recording_t rec;
    if (recording_load(path, &rec) != 0) {
        fprintf(stderr, "cannot read %s\n", path);
        return 1;
    }
    printf("%s: %d samples (%.2f s), target %s %.2f Hz\n", path, rec.count,
           (double)rec.count / SAMPLE_RATE_HZ, NOTE_NAME[target], NOTE_FREQ[target]);
    printf("gate %.3f  yin threshold %.2f  min confidence %.2f\n\n", RMS_GATE, YIN_THRESHOLD, MIN_CONFIDENCE);
    printf("  time_s    rms   conf   freq_Hz    cents\n");

    win_t *w;
    int n = run_windows(&rec, target, YIN_THRESHOLD, &w);
    for (int i = 0; i < n; i++) {
        if (w[i].rms < RMS_GATE) {
            printf("%8.3f  %.3f      -         -        -   below gate\n", w[i].t, w[i].rms);
        } else if (is_valid(&w[i], RMS_GATE, MIN_CONFIDENCE)) {
            printf("%8.3f  %.3f  %.3f  %8.3f  %+7.2f\n", w[i].t, w[i].rms, w[i].conf, w[i].freq, w[i].cents);
        } else {
            printf("%8.3f  %.3f  %.3f         -        -   no pitch\n", w[i].t, w[i].rms, w[i].conf);
        }
    }

    pluck_t plucks[32];
    int np = find_plucks(w, n, RMS_GATE, MIN_CONFIDENCE, plucks, 32);
    printf("\nplucks (settled = readings stay within %.1f c of the final pitch):\n", STABLE_CENTS);
    printf("  start_s  valid  sustain_s  settle_s  final_c   MAD_c\n");
    for (int i = 0; i < np; i++) {
        printf("  %7.2f  %4.0f%%  %9.2f  %8.2f  %+7.2f  %6.2f\n", plucks[i].start_s, 100 * plucks[i].valid_frac,
               plucks[i].sustain_s, plucks[i].settle_s, plucks[i].final_cents, plucks[i].mad);
    }
    if (np == 0) printf("  none above the gate\n");
    printf("\nsettle_s sets ONSET_SKIP_MS (main/config.h); sustain_s shows how long one pluck can be used.\n");
    free(w);
    recording_free(&rec);
    return 0;
}

// ---------------------------------------------------------------- parameter sweep

static const float GATES[] = {0.008f, 0.01f, 0.015f, 0.02f, 0.03f, 0.05f};
static const float YINS[] = {0.10f, 0.15f, 0.20f, 0.25f};
static const float CONFS[] = {0.80f, 0.85f, 0.90f, 0.95f};
#define N_GATES (int)(sizeof GATES / sizeof GATES[0])
#define N_YINS (int)(sizeof YINS / sizeof YINS[0])
#define N_CONFS (int)(sizeof CONFS / sizeof CONFS[0])

typedef struct {
    float gate, yin, conf;
    int detected;        // pluck recordings that give at least MIN_READINGS valid readings
    int pluck_files;
    float usable_med;    // median over pluck recordings of total valid-reading time, s
    float settle_med;    // median attack settle time, s
    int false_readings;  // valid readings in noise recordings
} result_t;

#define MIN_READINGS 4   // the tuner needs 2 consistent readings; ask for a little more

static int cmp_result(const void *a, const void *b)
{
    const result_t *x = a, *y = b;
    if (x->false_readings != y->false_readings) return x->false_readings - y->false_readings;
    if (x->detected != y->detected) return y->detected - x->detected;
    return (y->usable_med > x->usable_med) - (y->usable_med < x->usable_med);
}

static int sweep(int nfiles, char **paths)
{
    typedef struct { win_t *w[N_YINS]; int n; bool noise; } file_t;
    file_t *files = calloc(nfiles, sizeof *files);
    int used = 0, noise_files = 0;
    for (int f = 0; f < nfiles; f++) {
        string_id_t target = recording_string_from_name(paths[f]);
        recording_t rec;
        if (target == NUM_STRINGS || recording_load(paths[f], &rec) != 0) {
            fprintf(stderr, "skipped %s (name it <NOTE>_..., e.g. E2_take1.txt)\n", paths[f]);
            continue;
        }
        files[used].noise = is_noise_file(paths[f]);
        noise_files += files[used].noise;
        for (int y = 0; y < N_YINS; y++) files[used].n = run_windows(&rec, target, YINS[y], &files[used].w[y]);
        recording_free(&rec);
        used++;
    }
    printf("%d recordings (%d of them noise). Sorted: fewest false readings, then most plucks detected,\n"
           "then the longest usable time per pluck.\n\n", used, noise_files);

    const float hop_s = (float)WINDOW_HOP / SAMPLE_RATE_HZ;
    int nres = N_GATES * N_YINS * N_CONFS, k = 0;
    result_t *res = calloc(nres, sizeof *res);
    for (int g = 0; g < N_GATES; g++)
        for (int y = 0; y < N_YINS; y++)
            for (int c = 0; c < N_CONFS; c++) {
                result_t r = {GATES[g], YINS[y], CONFS[c], 0, 0, NAN, NAN, 0};
                float usable[512], settles[512];
                int nu = 0, nset = 0;
                for (int f = 0; f < used; f++) {
                    const win_t *w = files[f].w[y];
                    int valid = 0;
                    for (int i = 0; i < files[f].n; i++) valid += is_valid(&w[i], GATES[g], CONFS[c]);
                    if (files[f].noise) { r.false_readings += valid; continue; }
                    r.pluck_files++;
                    r.detected += valid >= MIN_READINGS;
                    if (nu < 512) usable[nu++] = valid * hop_s;
                    pluck_t p[32];
                    int np = find_plucks(w, files[f].n, GATES[g], CONFS[c], p, 32);
                    if (np > 0 && !isnan(p[0].settle_s) && nset < 512) settles[nset++] = p[0].settle_s;
                }
                r.usable_med = median(usable, nu);
                r.settle_med = median(settles, nset);
                res[k++] = r;
            }
    qsort(res, nres, sizeof *res, cmp_result);

    printf("   gate   yin   conf | detected  usable_med  settle_med | false\n");
    for (int i = 0; i < nres; i++) {
        const result_t *r = &res[i];
        bool current = fabsf(r->gate - RMS_GATE) < 1e-6f && fabsf(r->yin - YIN_THRESHOLD) < 1e-6f &&
                       fabsf(r->conf - MIN_CONFIDENCE) < 1e-6f;
        if (i >= 15 && !current) continue;
        printf("%s %5.3f  %4.2f  %4.2f | %4d/%-3d  %9.2fs  %9.2fs | %5d%s\n", current ? "*" : " ", r->gate, r->yin,
               r->conf, r->detected, r->pluck_files, r->usable_med, r->settle_med, r->false_readings,
               current ? "   <- current" : "");
    }
    if (noise_files == 0) {
        printf("\nNo noise recordings, so low gates look free. Record a few seconds with no pluck (motor jogging,\n"
               "display updating) and save them as <NOTE>_noise_*.txt before trusting a lower gate.\n");
    }
    printf("\nusable = time a pluck gives valid readings; settle = attack glide (sets ONSET_SKIP_MS).\n"
           "Update RMS_GATE / YIN_THRESHOLD / MIN_CONFIDENCE in components/tuner_core/include/analysis.h.\n");
    for (int f = 0; f < used; f++)
        for (int y = 0; y < N_YINS; y++) free(files[f].w[y]);
    free(files);
    free(res);
    return 0;
}

int main(int argc, char **argv)
{
    if (argc >= 3 && strcmp(argv[1], "--sweep") == 0) {
        return sweep(argc - 2, argv + 2);
    }
    if (argc < 2 || argc > 3) {
        fprintf(stderr, "usage: %s <recording.txt> [E2|A2|D3|G3|B3|E4]\n"
                        "       %s --sweep <recordings...>\n", argv[0], argv[0]);
        return 2;
    }
    return show_file(argv[1], argc == 3 ? argv[2] : NULL);
}
