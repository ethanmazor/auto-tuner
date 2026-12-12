#pragma once

#include <stdbool.h>

// Tuning policy. All counts here are in "tighten units": positive raises the pitch.
// The caller converts to motor counts with the per-string tighten sign.
#define IN_TUNE_CENTS      5.0f    // |error| at or below this is in tune
#define SHARP_AIM_CENTS  -15.0f    // when sharp, aim this far flat so the last approach is upward
#define MOVE_DAMPING       0.75f   // move this fraction of the computed distance
#define CONSISTENT_CENTS   5.0f    // two readings this close agree
#define MIN_MOVE_COUNTS    30      // the motor coasts ~30 counts after braking anyway (bench), so smaller is pointless
#define MAX_MOVE_COUNTS    1140    // 1/4 output turn
#define DIRECTION_MIN_FRACTION 0.2f  // first move must achieve this fraction of the predicted change
                                     // (low because k is uncertain until each string is calibrated)
#define FAULT_SHARP_CENTS  150.0f  // a reading this sharp means wrong string or a bad reading: stop
#define ATTEMPT_MAX_COUNTS 9100    // 2 output turns per attempt, then stop

bool tuning_in_tune(float cents);

// Two readings agree closely enough to act on.
bool tuning_consistent(float cents_a, float cents_b);

// Counts to move for a reading `cents` away from target, with k = cents per count (> 0).
// Returns 0 when in tune. Never returns a tightening move unless the string is flat
// of the in-tune band, so a bad "sharp" reading can only ever loosen the string.
int tuning_move(float cents, float k);

// After moving `counts`, did the pitch go the commanded way by a plausible amount?
bool tuning_direction_ok(float cents_before, float cents_after, int counts, float k);
