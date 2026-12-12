// Host tests for tuner_core: synthetic plucks, ring buffer, tuning math, recorded plucks.
#include <dirent.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "analysis.h"
#include "notes.h"
#include "pitch.h"
#include "recording.h"
#include "tuning.h"
#include "window.h"

static int failures = 0;
static int checks = 0;

#define CHECK(cond)                                                         \
    do {                                                                    \
        checks++;                                                           \
        if (!(cond)) {                                                      \
            failures++;                                                     \
            printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);          \
        }                                                                   \
    } while (0)

#define CHECK_NEAR(actual, expected, tol)                                   \
    do {                                                                    \
        checks++;                                                           \
        double a_ = (actual), e_ = (expected);                              \
        if (fabs(a_ - e_) > (tol)) {                                        \
            failures++;                                                     \
            printf("FAIL %s:%d: %s = %.3f, expected %.3f ± %.3f\n",         \
                   __FILE__, __LINE__, #actual, a_, e_, (double)(tol));     \
        }                                                                   \
    } while (0)

// ---------------------------------------------------------------- signal generation

static unsigned rng_state = 12345;

static float noise(void)  // uniform −1…+1, deterministic
{
    rng_state = rng_state * 1103515245u + 12345u;
    return (float)((rng_state >> 8) & 0xFFFF) / 32768.0f - 1.0f;
}

// A plucked-string-like tone: harmonics 1..6 with 1/h amplitudes, faster decay for
// higher harmonics, optional inharmonicity b, plus white noise.
static void make_pluck(float *x, int n, float f0, float b, float second_harmonic_gain)
{
    for (int i = 0; i < n; i++) {
        float t = (float)i / SAMPLE_RATE_HZ;
        float s = 0.0f;
        for (int h = 1; h <= 6; h++) {
            float fh = h * f0 * sqrtf(1.0f + b * h * h);
            float amp = (h == 2) ? second_harmonic_gain : 1.0f / h;
            float decay = expf(-t * (1.0f + 0.5f * h));
            s += amp * decay * sinf(2.0f * (float)M_PI * fh * t + 0.7f * h);
        }
        x[i] = 0.25f * s + 0.003f * noise();
    }
}

static float x[WINDOW_SIZE];

// ---------------------------------------------------------------- tests

static void test_notes(void)
{
    CHECK_NEAR(cents_between(220.0f, 110.0f), 1200.0, 1e-3);
    CHECK_NEAR(cents_between(NOTE_FREQ[STR_A2], NOTE_FREQ[STR_A2]), 0.0, 1e-4);
    CHECK_NEAR(cents_between(offset_by_cents(100.0f, -37.0f), 100.0f), -37.0, 1e-3);
}

static void test_pitch_synthetic(void)
{
    const float offsets[] = {0.0f, 20.0f, -20.0f, 150.0f, -150.0f, 350.0f, -350.0f};
    float worst = 0.0f;
    for (int s = 0; s < NUM_STRINGS; s++) {
        for (unsigned i = 0; i < sizeof offsets / sizeof offsets[0]; i++) {
            float f = offset_by_cents(NOTE_FREQ[s], offsets[i]);
            make_pluck(x, WINDOW_SIZE, f, 0.0f, 0.5f);
            reading_t r = analyze_window(x, s);
            CHECK(r.signal);
            CHECK(r.valid);
            CHECK_NEAR(r.cents, offsets[i], 0.2);
            float err = fabsf(r.cents - offsets[i]);
            if (r.valid && err > worst) {
                worst = err;
            }
        }
    }
    printf("  synthetic plucks: worst error %.3f cents\n", worst);
}

static void test_pitch_strong_second_harmonic(void)
{
    // Octave-heavy tone (2nd harmonic 3× the fundamental) must still read the fundamental.
    for (int s = 0; s < NUM_STRINGS; s++) {
        make_pluck(x, WINDOW_SIZE, NOTE_FREQ[s], 0.0f, 3.0f);
        reading_t r = analyze_window(x, s);
        CHECK(r.valid);
        CHECK_NEAR(r.cents, 0.0, 0.5);
    }
}

static void test_pitch_inharmonic(void)
{
    // Steel strings have slightly sharp overtones (inharmonicity B ≈ 1e-5…1e-4), which
    // pulls the reading a little above the fundamental, as it does for the ear.
    // Check the pull stays small and sharp-side.
    for (int s = 0; s < NUM_STRINGS; s++) {
        make_pluck(x, WINDOW_SIZE, NOTE_FREQ[s], 1e-4f, 0.5f);
        reading_t r = analyze_window(x, s);
        CHECK(r.valid);
        CHECK_NEAR(r.cents, 1.0, 1.0);
    }
}

static void test_pitch_rejects(void)
{
    // Silence: below the gate.
    memset(x, 0, sizeof x);
    reading_t r = analyze_window(x, STR_E2);
    CHECK(!r.signal);
    CHECK(!r.valid);

    // Loud noise: signal, but no pitch.
    for (int i = 0; i < WINDOW_SIZE; i++) {
        x[i] = 0.3f * noise();
    }
    r = analyze_window(x, STR_E2);
    CHECK(r.signal);
    CHECK(!r.valid);

    // 5 semitones off (outside the ±4 semitone window): rejected, not clamped to the edge.
    make_pluck(x, WINDOW_SIZE, offset_by_cents(NOTE_FREQ[STR_D3], 500.0f), 0.0f, 0.5f);
    r = analyze_window(x, STR_D3);
    CHECK(!r.valid);
    make_pluck(x, WINDOW_SIZE, offset_by_cents(NOTE_FREQ[STR_D3], -500.0f), 0.0f, 0.5f);
    r = analyze_window(x, STR_D3);
    CHECK(!r.valid);

    // Wrong string plucked: A2 while E2 is selected (500 cents sharp).
    make_pluck(x, WINDOW_SIZE, NOTE_FREQ[STR_A2], 0.0f, 0.5f);
    r = analyze_window(x, STR_E2);
    CHECK(!r.valid);
}

static void test_window(void)
{
    static window_t w;
    float chunk[256];
    float out[WINDOW_SIZE];

    window_reset(&w);
    int next = 0;  // value of the next sample pushed
    for (int c = 0; c < WINDOW_SIZE / 256; c++) {
        CHECK(!window_ready(&w));
        for (int i = 0; i < 256; i++) {
            chunk[i] = (float)next++;
        }
        window_push(&w, chunk, 256);
    }
    CHECK(window_ready(&w));
    window_copy(&w, out);
    CHECK(out[0] == 0.0f && out[WINDOW_SIZE - 1] == (float)(WINDOW_SIZE - 1));
    CHECK(!window_ready(&w));

    // One hop later: ready again, still oldest-first.
    for (int c = 0; c < WINDOW_HOP / 256; c++) {
        CHECK(!window_ready(&w));
        for (int i = 0; i < 256; i++) {
            chunk[i] = (float)next++;
        }
        window_push(&w, chunk, 256);
    }
    CHECK(window_ready(&w));
    window_copy(&w, out);
    CHECK(out[0] == (float)WINDOW_HOP);
    CHECK(out[WINDOW_SIZE - 1] == (float)(next - 1));
    for (int i = 1; i < WINDOW_SIZE; i++) {
        if (out[i] != out[i - 1] + 1.0f) {
            CHECK(!"window out of order");
            break;
        }
    }

    window_reset(&w);
    CHECK(!window_ready(&w));
}

static void test_tuning(void)
{
    const float k = 0.03f;

    // In the band: no move.
    CHECK(tuning_move(0.0f, k) == 0);
    CHECK(tuning_move(4.9f, k) == 0);
    CHECK(tuning_move(-4.9f, k) == 0);
    CHECK(tuning_in_tune(IN_TUNE_CENTS) && !tuning_in_tune(IN_TUNE_CENTS + 0.1f));

    // Flat: tighten 75% of the way to the target.
    CHECK(tuning_move(-10.0f, k) == 250);  // 0.75 × 10 / 0.03
    CHECK(tuning_move(-6.0f, k) == 150);

    // Sharp: loosen to 15 cents flat, never tighten.
    CHECK(tuning_move(10.0f, k) == -625);  // 0.75 × (−15 − 10) / 0.03
    CHECK(tuning_move(5.5f, k) < 0);
    for (float c = -4.9f; c < 200.0f; c += 0.7f) {
        CHECK(tuning_move(c, k) <= 0);
    }

    // Caps and minimum.
    CHECK(tuning_move(-300.0f, k) == MAX_MOVE_COUNTS);
    CHECK(tuning_move(300.0f, k) == -MAX_MOVE_COUNTS);
    CHECK(tuning_move(-5.1f, 1.0f) == MIN_MOVE_COUNTS);

    // Consistency.
    CHECK(tuning_consistent(-20.0f, -16.0f));
    CHECK(!tuning_consistent(-20.0f, -10.0f));

    // Direction check: tightening 250 counts predicts +7.5 cents.
    CHECK(tuning_direction_ok(-10.0f, -3.0f, 250, k));   // +7 cents: good
    CHECK(tuning_direction_ok(-10.0f, -7.5f, 250, k));   // +2.5 (33%): plausible
    CHECK(!tuning_direction_ok(-10.0f, -9.0f, 250, k));  // +1 (13%): not moving
    CHECK(!tuning_direction_ok(-10.0f, -14.0f, 250, k)); // wrong way
    CHECK(tuning_direction_ok(10.0f, -5.0f, -625, k));   // loosening, went down
    CHECK(!tuning_direction_ok(10.0f, 20.0f, -625, k));  // loosening, went up
}

// ---------------------------------------------------------------- recorded plucks

static int compare_floats(const void *a, const void *b)
{
    float fa = *(const float *)a, fb = *(const float *)b;
    return (fa > fb) - (fa < fb);
}

// Recorded plucks: data/<NOTE>_<anything>.txt, raw 12-bit samples at 8 kHz, one per line.
// The true tuning of a recording is unknown, so this checks that readings are found
// and stable, and prints the median for comparison with a reference tuner.
static void test_one_recording(const char *path, string_id_t s)
{
    recording_t rec;
    if (recording_load(path, &rec) != 0) {
        CHECK(!"cannot open recording");
        return;
    }

    static window_t w;
    static float cents[4096];
    int num_cents = 0;
    int num_signal = 0;
    window_reset(&w);

    for (int i = 0; i < rec.count; i++) {
        float sample = raw_to_sample(rec.raw[i]);
        window_push(&w, &sample, 1);
        if (window_ready(&w)) {
            window_copy(&w, x);
            reading_t r = analyze_window(x, s);
            num_signal += r.signal;
            if (r.valid && num_cents < 4096) {
                cents[num_cents++] = r.cents;
            }
        }
    }
    recording_free(&rec);

    CHECK(num_cents >= 3);
    if (num_cents == 0) {
        printf("  %s: no valid readings (%d windows with signal)\n", path, num_signal);
        return;
    }

    qsort(cents, num_cents, sizeof cents[0], compare_floats);
    float median = cents[num_cents / 2];
    float deviations[4096];
    for (int i = 0; i < num_cents; i++) {
        deviations[i] = fabsf(cents[i] - median);
    }
    qsort(deviations, num_cents, sizeof deviations[0], compare_floats);
    float mad = deviations[num_cents / 2];

    printf("  %s: %d/%d windows valid, median %+.1f cents, MAD %.2f\n",
           path, num_cents, num_signal, median, mad);
    CHECK(mad < 2.0f);
}

static void test_recordings(void)
{
    DIR *dir = opendir(DATA_DIR);
    int found = 0;
    if (dir) {
        struct dirent *e;
        while ((e = readdir(dir)) != NULL) {
            string_id_t s = recording_string_from_name(e->d_name);
            if (!strstr(e->d_name, ".txt") || s == NUM_STRINGS) {
                continue;
            }
            char path[1024];
            snprintf(path, sizeof path, "%s/%s", DATA_DIR, e->d_name);
            test_one_recording(path, s);
            found++;
        }
        closedir(dir);
    }
    if (found == 0) {
        printf("  no recordings in %s (skipped)\n", DATA_DIR);
    }
}

// ---------------------------------------------------------------- main

int main(void)
{
    printf("notes\n");                    test_notes();
    printf("pitch: synthetic\n");         test_pitch_synthetic();
    printf("pitch: strong 2nd harmonic\n"); test_pitch_strong_second_harmonic();
    printf("pitch: inharmonic\n");        test_pitch_inharmonic();
    printf("pitch: rejects\n");           test_pitch_rejects();
    printf("window\n");                   test_window();
    printf("tuning\n");                   test_tuning();
    printf("recordings\n");               test_recordings();

    printf("\n%d checks, %d failures\n", checks, failures);
    return failures == 0 ? 0 : 1;
}
