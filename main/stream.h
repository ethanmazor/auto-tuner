#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "analysis.h"

// Diagnostic stream for tools/viewer.html (text, one record per line):
//   C <sample_rate> <rms_gate> <yin_threshold> <min_confidence> <brake_lead> <settle_ms> <onset_ms>
//                                                                 once, when the stream starts
//   S <raw> <raw> ...                                             every ADC frame (raw 12-bit codes)
//   P <note> <valid> <freq> <cents> <confidence> <rms> <clipped>  every analysis window
//   T <state> <note> <signal> <fault or ->                       when the device state changes
//                                       (signal: QUIET = PLUCK, NO_PITCH, OK)
//   M <commanded> <moved> <motor_on_ms> <result>                  after every motor move (TEST: commanded = ±ms)
//   E <count>                                                     when the encoder count changes
//   K <note> <tighten_counts> <cents_before> <cents_after>        measured effect of each tuning move
//   A <note> <event> <moves> <counts> <ms> <cents> [reason]       tuning attempt: START, IN_TUNE, FAULT,
//                                                                 CANCEL or TIMEOUT
// A P line describes the WINDOW_SIZE samples sent just before it.
// Other lines (ESP_LOG output) may appear in between; the viewer shows them as log text.

#include "motor.h"
#include "shared.h"

void stream_start(void);
void stream_stop(void);
bool stream_active(void);

void stream_samples(const uint16_t *raw, int n);
void stream_reading(string_id_t target, const reading_t *r, bool clipped);
void stream_status(const status_t *status);
void stream_move(int commanded, const move_result_t *result);
void stream_encoder(int count);
void stream_printf(const char *fmt, ...);  // any other record; sent only while streaming
