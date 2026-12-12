// Cents arithmetic: the error between two frequencies, and a frequency shifted by a number of cents.
// 100 cents = 1 semitone; 1200 cents = 1 octave.

#include "notes.h"

#include <math.h>

const float NOTE_FREQ[NUM_STRINGS] = {82.41f, 110.00f, 146.83f, 196.00f, 246.94f, 329.63f};
const char *const NOTE_NAME[NUM_STRINGS] = {"E2", "A2", "D3", "G3", "B3", "E4"};

float cents_between(float freq, float target)
{
    return 1200.0f * log2f(freq / target);
}

float offset_by_cents(float freq, float cents)
{
    return freq * exp2f(cents / 1200.0f);
}
