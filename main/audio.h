#pragma once

#include <stdbool.h>
#include <stdint.h>

// Piezo input: ADC1 continuous mode at SAMPLE_RATE_HZ.

void audio_init(void);

// Block until up to `max` raw 12-bit samples are available; return how many were read.
// Sets *clipped if any sample was near the rails.
int audio_read(uint16_t *raw, int max, bool *clipped);

// Discard all buffered audio (call after a motor move).
void audio_flush(void);
