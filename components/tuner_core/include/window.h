#pragma once

#include <stdbool.h>

// Sliding analysis window over the audio stream.
// Push samples as they arrive; when window_ready() is true, window_copy() gives the
// latest WINDOW_SIZE samples (oldest first) and starts counting the next hop.
#define WINDOW_SIZE 2048  // ≈ 256 ms at 8 kHz, ≈ 21 periods of low E
#define WINDOW_HOP  512   // a new analysis every 64 ms (75% overlap)

typedef struct {
    float buf[WINDOW_SIZE];
    int head;         // index where the next sample goes
    int filled;       // samples stored, up to WINDOW_SIZE
    int since_copy;   // samples pushed since the last window_copy()
} window_t;

void window_reset(window_t *w);
void window_push(window_t *w, const float *x, int n);
bool window_ready(const window_t *w);
void window_copy(window_t *w, float out[WINDOW_SIZE]);
