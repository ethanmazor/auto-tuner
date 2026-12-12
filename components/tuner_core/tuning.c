// Tuning decisions: the in-tune band, whether two readings agree, how many encoder counts to move
// for a cents error (0.75 x error / k, clamped), and whether the pitch moved the expected way.

#include "tuning.h"

#include <math.h>

bool tuning_in_tune(float cents)
{
    return fabsf(cents) <= IN_TUNE_CENTS;
}

bool tuning_consistent(float cents_a, float cents_b)
{
    return fabsf(cents_a - cents_b) <= CONSISTENT_CENTS;
}

int tuning_move(float cents, float k)
{
    if (tuning_in_tune(cents)) {
        return 0;
    }

    float aim = cents > 0.0f ? SHARP_AIM_CENTS : 0.0f;
    int counts = (int)lroundf(MOVE_DAMPING * (aim - cents) / k);

    // String protection: tighten only when the string is flat of the in-tune band.
    if (counts > 0 && cents >= -IN_TUNE_CENTS) {
        return 0;
    }

    if (counts > 0 && counts < MIN_MOVE_COUNTS) {
        counts = MIN_MOVE_COUNTS;
    } else if (counts < 0 && counts > -MIN_MOVE_COUNTS) {
        counts = -MIN_MOVE_COUNTS;
    }

    if (counts > MAX_MOVE_COUNTS) {
        counts = MAX_MOVE_COUNTS;
    } else if (counts < -MAX_MOVE_COUNTS) {
        counts = -MAX_MOVE_COUNTS;
    }
    return counts;
}

bool tuning_direction_ok(float cents_before, float cents_after, int counts, float k)
{
    if (counts == 0) {
        return true;
    }
    float predicted = (float)counts * k;
    float observed = cents_after - cents_before;
    bool same_direction = (predicted > 0.0f) == (observed > 0.0f);
    return same_direction && fabsf(observed) >= DIRECTION_MIN_FRACTION * fabsf(predicted);
}
