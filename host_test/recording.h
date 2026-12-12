#pragma once

#include "notes.h"

// A recording: raw 12-bit ADC codes at SAMPLE_RATE_HZ.
// File format: numbers separated by whitespace/newlines. Non-numeric tokens are skipped,
// so a saved diagnostic stream ("S 2048 2051 ...") loads too.
typedef struct {
    int *raw;
    int count;
} recording_t;

// Returns 0 on success. Free with recording_free().
int recording_load(const char *path, recording_t *rec);
void recording_free(recording_t *rec);

// String from a file name like ".../E2_take1.txt"; returns NUM_STRINGS if there is no prefix.
string_id_t recording_string_from_name(const char *path);
