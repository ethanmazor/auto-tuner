// YIN pitch detection, implemented from the paper:
//   A. de Cheveigne and H. Kawahara, "YIN, a fundamental frequency estimator for speech and music,"
//   J. Acoust. Soc. Am. 111(4), 1917-1930, 2002. https://doi.org/10.1121/1.1458024
// Steps 1-5 below follow the paper (difference function, cumulative mean normalized difference,
// absolute threshold, parabolic interpolation). Step 6 is this project's refinement for short periods.

#include "pitch.h"

#include <math.h>

float remove_mean_rms(float *x, int n)
{
    float mean = 0.0f;
    for (int i = 0; i < n; i++) {
        mean += x[i];
    }
    mean /= (float)n;

    float sum_sq = 0.0f;
    for (int i = 0; i < n; i++) {
        x[i] -= mean;
        sum_sq += x[i] * x[i];
    }
    return sqrtf(sum_sq / (float)n);
}

#define REFINE_LAG 400  // lag (samples) used to refine the period, see step 6

// Difference function at one lag: sum over `width` samples of (x[j] − x[j + tau])².
static float diff_at(const float *x, int width, int tau)
{
    float sum = 0.0f;
    for (int j = 0; j < width; j++) {
        float delta = x[j] - x[j + tau];
        sum += delta * delta;
    }
    return sum;
}

// Fit a parabola through (−1, a), (0, b), (+1, c); return the x of its vertex (−0.5…+0.5).
static float parabola_vertex(float a, float b, float c)
{
    float denom = a - 2.0f * b + c;
    if (denom <= 0.0f) {
        return 0.0f;  // not a minimum: keep the integer lag
    }
    return 0.5f * (a - c) / denom;
}

pitch_t pitch_yin(const float *x, int n, float fs, float fmin, float fmax, float threshold)
{
    pitch_t result = {0};

    int tau_min = (int)floorf(fs / fmax);
    int tau_max = (int)ceilf(fs / fmin);
    if (tau_min < 2) {
        tau_min = 2;
    }
    if (tau_max > PITCH_MAX_LAG) {
        tau_max = PITCH_MAX_LAG;
    }
    int last = tau_max + 1;  // one extra lag so the neighbor of tau_max is known
    int width = n - last;    // samples summed for each lag
    if (tau_min >= tau_max || width <= 0) {
        return result;
    }

    // Step 1: difference function for every lag up to `last`.
    float diff[PITCH_MAX_LAG + 2];
    diff[0] = 0.0f;
    for (int tau = 1; tau <= last; tau++) {
        diff[tau] = diff_at(x, width, tau);
    }

    // Step 2: cumulative mean normalized difference (CMNDF). Starts at 1, dips near 0 at the period.
    float cmndf[PITCH_MAX_LAG + 2];
    cmndf[0] = 1.0f;
    float running_sum = 0.0f;
    for (int tau = 1; tau <= last; tau++) {
        running_sum += diff[tau];
        cmndf[tau] = running_sum > 0.0f ? diff[tau] * (float)tau / running_sum : 1.0f;
    }

    // Step 3: first lag under the threshold, then follow it down to the bottom of that dip.
    int best = -1;
    for (int tau = tau_min; tau <= tau_max; tau++) {
        if (cmndf[tau] < threshold) {
            while (tau + 1 <= last && cmndf[tau + 1] < cmndf[tau]) {
                tau++;
            }
            best = tau;
            break;
        }
    }

    // Step 4: the dip must be a true minimum strictly inside the search range,
    // otherwise the real period lies outside [fmin, fmax].
    if (best < 0 || best <= tau_min || best >= tau_max) {
        return result;
    }
    if (cmndf[best - 1] < cmndf[best]) {
        return result;
    }

    // Step 5: refine to a fractional lag on the raw difference function.
    float period = (float)best + parabola_vertex(diff[best - 1], diff[best], diff[best + 1]);

    // Step 6: a 3-point parabola can be off by ~0.1 sample, which is over 1 cent when the
    // period is short (E4 ≈ 24 samples). The dip m periods away has the same shape, so
    // locating it and dividing by m shrinks that error m times.
    int m = REFINE_LAG / best;
    if (m >= 2) {
        int center = (int)lroundf((float)m * period);
        int reach = m / 4 + 1;  // the m-th dip is within ±m × (step 5 error) of center
        int width_m = n - (center + reach + 1);
        int lag_m = center;
        float d_m = INFINITY;
        for (int lag = center - reach; lag <= center + reach; lag++) {
            float d = diff_at(x, width_m, lag);
            if (d < d_m) {
                d_m = d;
                lag_m = lag;
            }
        }
        float shift = parabola_vertex(diff_at(x, width_m, lag_m - 1), d_m,
                                      diff_at(x, width_m, lag_m + 1));
        period = ((float)lag_m + shift) / (float)m;
    }

    result.freq = fs / period;
    result.confidence = 1.0f - cmndf[best];
    result.valid = true;
    return result;
}
