#pragma once

#include <stdbool.h>

// Longest period (in samples) pitch_yin() can search. 8 kHz / 512 ≈ 15.6 Hz, far below low E.
#define PITCH_MAX_LAG 512

typedef struct {
    float freq;        // Hz (0 if not valid)
    float confidence;  // 1 − CMNDF at the chosen period: 1 = perfectly periodic, 0 = noise
    bool valid;        // a clear period was found inside [fmin, fmax]
} pitch_t;

// Subtract the mean from x in place; return the RMS of the result.
float remove_mean_rms(float *x, int n);

// YIN pitch estimate of x (n samples at fs Hz), searching only fmin..fmax.
// threshold: CMNDF dip depth that counts as "periodic" (typ. 0.10–0.20).
// The result is valid only if a dip under threshold is a true local minimum
// strictly inside the search range, so out-of-range pitches are rejected.
pitch_t pitch_yin(const float *x, int n, float fs, float fmin, float fmax, float threshold);
