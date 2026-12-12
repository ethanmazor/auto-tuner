#pragma once

#include <stdbool.h>

#include "notes.h"
#include "window.h"

// One analysis window → one reading. Used by tuner_task and by the host tests,
// so recorded plucks are analyzed exactly like live audio.

#define SAMPLE_RATE_HZ  8000
#define SEARCH_CENTS    400.0f  // search target ±4 semitones
#define RMS_GATE        0.02f   /* est. — below this there is no usable signal */
#define YIN_THRESHOLD   0.15f   /* est. */
#define MIN_CONFIDENCE  0.85f   /* est. — readings below this are rejected */

typedef struct {
    bool signal;       // RMS above the gate
    bool valid;        // a trustworthy pitch was found
    float freq;        // Hz
    float cents;       // error vs the target string, positive = sharp
    float rms;
    float confidence;
} reading_t;

// 12-bit ADC code → sample in −1…+1.
static inline float raw_to_sample(int raw)
{
    return (float)(raw - 2048) / 2048.0f;
}

// The three thresholds that decide whether a window gives a reading. The firmware uses the
// defaults above; host_test/analyze --sweep tries other values on recordings.
typedef struct {
    float rms_gate;
    float yin_threshold;
    float min_confidence;
} analysis_params_t;

#define ANALYSIS_DEFAULTS ((analysis_params_t){RMS_GATE, YIN_THRESHOLD, MIN_CONFIDENCE})

// Analyze WINDOW_SIZE samples for string `target`. Modifies x (removes the mean).
reading_t analyze_window_with(float *x, string_id_t target, const analysis_params_t *params);

static inline reading_t analyze_window(float *x, string_id_t target)
{
    analysis_params_t p = ANALYSIS_DEFAULTS;
    return analyze_window_with(x, target, &p);
}
