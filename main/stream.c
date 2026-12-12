// Diagnostic stream for tools/viewer.html. Sends text records over USB serial: a config line, raw
// sample blocks, readings, status and motor results. Stops itself if the PC stops reading.

#include "stream.h"

#include <stdarg.h>
#include <stdio.h>

#include "config.h"
#include "serial.h"

static bool active = false;

// Send one block; if the host stops reading, stop streaming instead of stalling the tuner.
static void send(const char *text, int len)
{
    if (len > 0 && !serial_write(text, (size_t)len)) {
        active = false;
    }
}

void stream_start(void)
{
    char line[96];
    int len = snprintf(line, sizeof line, "\nC %d %.4f %.3f %.3f %d %d %d\n", SAMPLE_RATE_HZ, RMS_GATE,
                       YIN_THRESHOLD, MIN_CONFIDENCE, BRAKE_LEAD_COUNTS, SETTLE_MS, ONSET_SKIP_MS);
    active = true;
    send(line, len);
}

void stream_printf(const char *fmt, ...)
{
    if (!active) {
        return;
    }
    char line[128];
    va_list args;
    va_start(args, fmt);
    int len = vsnprintf(line, sizeof line, fmt, args);
    va_end(args);
    send(line, len < (int)sizeof line ? len : (int)sizeof line - 1);
}

void stream_stop(void)
{
    active = false;
}

bool stream_active(void)
{
    return active;
}

void stream_samples(const uint16_t *raw, int n)
{
    if (!active) {
        return;
    }
    static char line[2 + AUDIO_FRAME_SAMPLES * 5 + 2];  // "S" + up to " 4095" per sample + "\n"
    int len = 0;
    line[len++] = 'S';
    for (int i = 0; i < n && i < AUDIO_FRAME_SAMPLES; i++) {
        len += snprintf(&line[len], sizeof line - len, " %u", raw[i]);
    }
    line[len++] = '\n';
    send(line, len);
}

void stream_status(const status_t *s)
{
    if (!active) {
        return;
    }
    static const char *const SIGNAL_NAME[] = {"QUIET", "NO_PITCH", "OK"};  // QUIET = display shows PLUCK
    char line[80];
    const char *fault = s->state == STATE_FAULT && s->fault ? s->fault : "-";
    int len = snprintf(line, sizeof line, "T %s %s %s %s\n", state_name(s->state), NOTE_NAME[s->target],
                       SIGNAL_NAME[s->signal], fault);
    send(line, len);
}

void stream_move(int commanded, const move_result_t *m)
{
    if (!active) {
        return;
    }
    char line[64];
    int len = snprintf(line, sizeof line, "M %d %d %d %s\n",
                       commanded, m->moved, m->elapsed_ms, move_status_name(m->status));
    send(line, len);
}

void stream_encoder(int count)
{
    if (!active) {
        return;
    }
    char line[24];
    int len = snprintf(line, sizeof line, "E %d\n", count);
    send(line, len);
}

void stream_reading(string_id_t target, const reading_t *r, bool clipped)
{
    if (!active) {
        return;
    }
    char line[96];
    int len = snprintf(line, sizeof line, "P %s %d %.3f %.2f %.3f %.4f %d\n",
                       NOTE_NAME[target], r->valid, r->freq, r->cents, r->confidence, r->rms, clipped);
    send(line, len);
}
