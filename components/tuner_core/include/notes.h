#pragma once

// The six strings in standard tuning, low to high.
typedef enum {
    STR_E2,
    STR_A2,
    STR_D3,
    STR_G3,
    STR_B3,
    STR_E4,
    NUM_STRINGS
} string_id_t;

extern const float NOTE_FREQ[NUM_STRINGS];        // Hz
extern const char *const NOTE_NAME[NUM_STRINGS];  // "E2", "A2", ...

// Pitch difference in cents: positive = freq is sharp of target.
float cents_between(float freq, float target);

// Frequency that is `cents` away from `freq`.
float offset_by_cents(float freq, float cents);
