// One analysis window -> one reading: remove the DC offset, check the RMS gate, run YIN within
// +/-4 semitones of the target string and convert the result to cents. Shared by the firmware and
// the host tests, so recordings are analyzed exactly like live audio.

#include "analysis.h"

#include "pitch.h"

reading_t analyze_window_with(float *x, string_id_t target, const analysis_params_t *params)
{
    reading_t r = {0};

    r.rms = remove_mean_rms(x, WINDOW_SIZE);
    r.signal = r.rms >= params->rms_gate;
    if (!r.signal) {
        return r;
    }

    float f_target = NOTE_FREQ[target];
    float fmin = offset_by_cents(f_target, -SEARCH_CENTS);
    float fmax = offset_by_cents(f_target, +SEARCH_CENTS);
    pitch_t p = pitch_yin(x, WINDOW_SIZE, SAMPLE_RATE_HZ, fmin, fmax, params->yin_threshold);

    r.confidence = p.confidence;
    r.valid = p.valid && p.confidence >= params->min_confidence;
    if (r.valid) {
        r.freq = p.freq;
        r.cents = cents_between(p.freq, f_target);
    }
    return r;
}
