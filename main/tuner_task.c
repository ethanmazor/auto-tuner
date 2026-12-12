// Tuning task (core 1). Reads audio, analyzes each 2048-sample window with YIN and, when armed,
// runs the state machine: listen -> decide -> move the motor -> listen again, until the string is
// in tune or a safety check faults. Feeds the task watchdog while it runs.

#include "tuner_task.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "analysis.h"
#include "audio.h"
#include "config.h"
#include "esp_log.h"
#include "esp_task_wdt.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "motor.h"
#include "shared.h"
#include "stream.h"
#include "tuning.h"
#include "window.h"

// Owns audio and the motor. One loop: read audio → analyze → (when armed) decide and move.
// States and safety rules are described in docs/index.html (sections 9 and 10).

static const char *TAG = "tuner";

#define READING_HOLD_MS 500   // keep showing the last valid reading this long
#define NO_PITCH_MS     1000  // above the gate without a valid reading this long → "NO PITCH"

static status_t status = {.state = STATE_IDLE, .target = STR_E2, .signal = SIGNAL_QUIET};
static window_t window;
static bool cancel_pending;  // the queued Arm already stopped a move; don't treat it as a new arm

// One tuning attempt: from Arm until IN TUNE, a fault, a cancel or the idle timeout.
static struct {
    // listening
    bool in_pluck;            // audio above the gate since the last quiet window
    uint32_t ignore_until_ms; // skip readings before this (pluck attack, motor vibration)
    bool have_prev;           // prev_cents holds the first of a pair of readings
    float prev_cents;
    uint32_t last_signal_ms;  // for the idle timeout
    // moves
    int moves;
    int total_counts;         // encoder counts moved so far (both directions)
    bool measure_pending;     // a move happened: the next decision measures its effect
    float cents_before;       // decision value before that move
    int moved_tighten;        // counts it actually moved, + = tighter
    uint32_t in_tune_ms;      // when IN_TUNE was reached
    uint32_t start_ms;        // when the attempt was armed
    bool active;              // armed and not yet finished (for the viewer's attempt log)
} attempt;

static uint32_t now_ms(void)
{
    return xTaskGetTickCount() * portTICK_PERIOD_MS;
}

// Share the status with ui_task, and tell the viewer when something it shows has changed.
static void publish(void)
{
    static status_t sent;
    status_publish(&status);
    if (status.state != sent.state || status.target != sent.target || status.fault != sent.fault ||
        status.signal != sent.signal) {
        stream_status(&status);
        sent = status;
    }
}

static bool tuning(void)
{
    return status.state == STATE_LISTEN || status.state == STATE_MOVE;
}

static void select_string(int s)
{
    if (tuning()) {
        return;  // the target can't change under an active tuning attempt
    }
    status.target = (string_id_t)((s + NUM_STRINGS) % NUM_STRINGS);
    ESP_LOGI(TAG, "string %s", NOTE_NAME[status.target]);
}

static void go_idle(void)
{
    status.state = STATE_IDLE;
    status.fault = NULL;
}

// Tell the viewer how a tuning attempt ended (A record). Does nothing outside an attempt (e.g. jogs).
static void end_attempt(const char *event, float cents, const char *reason)
{
    if (!attempt.active) {
        return;
    }
    attempt.active = false;
    stream_printf("A %s %s %d %d %lu %.2f %s\n", NOTE_NAME[status.target], event, attempt.moves,
                  attempt.total_counts, (unsigned long)(now_ms() - attempt.start_ms), cents, reason ? reason : "");
}

static void fault(const char *reason)
{
    end_attempt("FAULT", NAN, reason);
    status.state = STATE_FAULT;
    status.fault = reason;
    ESP_LOGW(TAG, "fault: %s (Arm clears it)", reason);
}

// Audio recorded during a move is motor noise: drop it and start a fresh analysis window.
static void discard_audio(void)
{
    audio_flush();
    window_reset(&window);
}

// Run one motor move with the display showing MOVE. A failed move becomes a FAULT, a cancelled
// one goes to IDLE. Returns true if it completed; *moved gets the encoder counts actually moved.
static bool move(int counts, int *moved)
{
    tuner_state_t before = status.state;
    status.state = STATE_MOVE;
    publish();

    move_result_t m = motor_move(counts);
    ESP_LOGI(TAG, "move %+d: moved %+d (overshoot %+d) in %d ms, %s",
             counts, m.moved, (m.moved - counts) * (counts > 0 ? 1 : -1), m.elapsed_ms,
             move_status_name(m.status));
    stream_move(counts, &m);
    discard_audio();
    if (moved) {
        *moved = m.moved;
    }

    if (m.status == MOVE_DONE) {
        status.state = before;
    } else if (m.status == MOVE_CANCELLED) {
        status.state = STATE_IDLE;
        cancel_pending = true;  // the Arm / Stop that stopped the move is still queued
    } else {
        fault(move_status_name(m.status));
    }
    publish();
    return m.status == MOVE_DONE;
}

// Bench test: drive open-loop for `ms` and report what the encoder saw. Never faults.
static void test_drive(int ms)
{
    status.state = STATE_MOVE;
    publish();

    move_result_t m = motor_test(ms);
    ESP_LOGI(TAG, "test drive %+d ms: encoder %+d counts (%s)", ms,
             m.moved, m.moved == 0 ? "no counts: motor not turning, or encoder not wired" : "encoder OK");
    move_result_t shown = m;
    shown.status = MOVE_TEST;  // the viewer marks test rows by this; the sign of `ms` gives the direction
    stream_move(ms, &shown);
    discard_audio();

    status.state = STATE_IDLE;
    cancel_pending = m.status == MOVE_CANCELLED;
    publish();
}

// ---------------------------------------------------------------- tuning attempt

static void start_attempt(void)
{
    memset(&attempt, 0, sizeof attempt);
    attempt.last_signal_ms = now_ms();
    attempt.start_ms = now_ms();
    attempt.active = true;
    stream_printf("A %s START 0 0 0 nan\n", NOTE_NAME[status.target]);
    status.state = STATE_LISTEN;
    status.fault = NULL;
    ESP_LOGI(TAG, "tuning %s: pluck the string", NOTE_NAME[status.target]);
}

// Act on two consistent readings a and b (cents vs target).
static void decide(float a, float b)
{
    string_id_t s = status.target;
    float k = K_CENTS_PER_COUNT[s];
    float cents = (a + b) / 2.0f;

    // Effect of the previous move: log the measured k (calibration data) and, after the first
    // move, check the pitch went the commanded way (catches a wrong TIGHTEN_SIGN or a slipping coupler).
    if (attempt.measure_pending) {
        attempt.measure_pending = false;
        float change = cents - attempt.cents_before;
        stream_printf("K %s %d %.2f %.2f\n", NOTE_NAME[s], attempt.moved_tighten, attempt.cents_before, cents);
        if (attempt.moved_tighten != 0) {
            ESP_LOGI(TAG, "%s: %+d counts (tighten) changed pitch %+.1f c → k = %.3f c/count (config %.3f)",
                     NOTE_NAME[s], attempt.moved_tighten, change, change / attempt.moved_tighten, k);
        }
        if (attempt.moves == 1 &&
            !tuning_direction_ok(attempt.cents_before, cents, attempt.moved_tighten, k)) {
            ESP_LOGW(TAG, "pitch went %+.1f c after %+d tighten counts: check TIGHTEN_SIGN[%s] "
                     "(viewer: Calibrate) and that the motor grips the peg", change, attempt.moved_tighten,
                     NOTE_NAME[s]);
            fault("DIRECTION");
            return;
        }
    }

    if (cents > FAULT_SHARP_CENTS) {
        ESP_LOGW(TAG, "%+.0f c sharp: wrong string selected, or a bad reading", cents);
        fault("TOO SHARP");
        return;
    }
    if (tuning_in_tune(a) && tuning_in_tune(b)) {
        status.state = STATE_IN_TUNE;
        attempt.in_tune_ms = now_ms();
        ESP_LOGI(TAG, "%s IN TUNE (%+.1f c) after %d moves, %d counts", NOTE_NAME[s], cents,
                 attempt.moves, attempt.total_counts);
        end_attempt("IN_TUNE", cents, NULL);
        return;
    }

    int counts = tuning_move(cents, k);  // tighten units
    if (counts == 0) {
        return;  // in the band on average but not both readings: listen again
    }
    if (attempt.total_counts + abs(counts) > ATTEMPT_MAX_COUNTS) {
        fault("TURN LIMIT");
        return;
    }

    ESP_LOGI(TAG, "%s %+.1f c → move %+d (tighten)", NOTE_NAME[s], cents, counts);
    int moved = 0;
    if (!move(counts * TIGHTEN_SIGN[s], &moved)) {
        end_attempt("CANCEL", cents, NULL);  // cancelled (a fault already ended the attempt)
        return;  // move() set the state
    }
    attempt.moves++;
    attempt.total_counts += abs(moved);
    attempt.measure_pending = true;
    attempt.cents_before = cents;
    attempt.moved_tighten = moved * TIGHTEN_SIGN[s];
    attempt.ignore_until_ms = now_ms() + SETTLE_MS;  // the string may still ring: read it once it settles
    attempt.have_prev = false;
}

// One analysis window while armed: find a pluck, skip its attack, wait for two consistent readings.
static void listen(const reading_t *r)
{
    uint32_t now = now_ms();

    if (!r->signal) {
        attempt.in_pluck = false;
        attempt.have_prev = false;
        if (now - attempt.last_signal_ms > IDLE_TIMEOUT_MS) {
            ESP_LOGI(TAG, "no pluck for %d s: idle", IDLE_TIMEOUT_MS / 1000);
            end_attempt("TIMEOUT", NAN, NULL);
            go_idle();
        }
        return;
    }
    attempt.last_signal_ms = now;
    if (!attempt.in_pluck) {  // a new pluck: its first ~0.6 s glides in pitch
        attempt.in_pluck = true;
        attempt.have_prev = false;
        if ((int32_t)(now + ONSET_SKIP_MS - attempt.ignore_until_ms) > 0) {
            attempt.ignore_until_ms = now + ONSET_SKIP_MS;
        }
    }
    if (!r->valid || (int32_t)(now - attempt.ignore_until_ms) < 0) {
        return;
    }
    if (!attempt.have_prev || !tuning_consistent(attempt.prev_cents, r->cents)) {
        attempt.prev_cents = r->cents;  // start a new pair
        attempt.have_prev = true;
        return;
    }
    attempt.have_prev = false;  // the next decision needs two fresh readings
    decide(attempt.prev_cents, r->cents);
}

// After IN TUNE has been shown for a while: next string, and wait for the next Arm.
static void finish_in_tune(void)
{
    status.target = (string_id_t)((status.target + 1) % NUM_STRINGS);
    go_idle();
    ESP_LOGI(TAG, "next string: %s (move the tuner to its peg, then Arm)", NOTE_NAME[status.target]);
}

// ---------------------------------------------------------------- commands

static void handle_commands(void)
{
    command_t c;
    while (command_receive(&c)) {
        switch (c.type) {
        case CMD_ARM:
            stop_clear();
            if (cancel_pending) {
                cancel_pending = false;  // already handled: it stopped a move
            } else if (status.state == STATE_IDLE) {
                start_attempt();
            } else if (status.state == STATE_IN_TUNE) {
                finish_in_tune();        // skip the rest of the IN TUNE display
            } else {
                end_attempt("CANCEL", NAN, NULL);
                go_idle();
                ESP_LOGI(TAG, "cancelled: idle");
            }
            break;
        case CMD_STOP:
            stop_clear();
            cancel_pending = false;
            end_attempt("CANCEL", NAN, NULL);
            go_idle();
            break;
        case CMD_NEXT:       select_string(status.target + 1); break;
        case CMD_PREV:       select_string(status.target - 1); break;
        case CMD_SELECT:     select_string(c.arg); break;
        case CMD_STREAM_ON:
            stream_start();
            stream_status(&status);  // the viewer needs the state right away
            stream_encoder(motor_encoder_count());
            break;
        case CMD_STREAM_OFF: stream_stop(); break;
        case CMD_JOG:
            if (status.state == STATE_IDLE) {
                move(c.arg, NULL);
            }
            break;
        case CMD_TEST:
            if (status.state == STATE_IDLE) {
                test_drive(c.arg);
            }
            break;
        }
        publish();
    }
}

// ---------------------------------------------------------------- display + logging

// Track what the display needs from each reading: the held needle value and the signal message.
static void update_status(const reading_t *r)
{
    static uint32_t last_valid_ms, last_good_ms;  // good = valid or quiet
    uint32_t now = now_ms();

    if (r->valid) {
        status.cents = r->cents;
        last_valid_ms = now;
    }
    if (r->valid || !r->signal) {
        last_good_ms = now;
    }
    status.has_reading = r->valid || (status.has_reading && now - last_valid_ms < READING_HOLD_MS);
    status.signal = !r->signal                         ? SIGNAL_QUIET
                  : now - last_good_ms >= NO_PITCH_MS ? SIGNAL_NO_PITCH
                                                       : SIGNAL_OK;
}

static void log_reading(const reading_t *r, bool clipped)
{
    const char *clip = clipped ? "  CLIP" : "";
    if (r->valid) {
        ESP_LOGI(TAG, "%s  %7.2f Hz  %+6.1f c  conf %.2f  rms %.3f%s",
                 NOTE_NAME[status.target], r->freq, r->cents, r->confidence, r->rms, clip);
    } else {
        ESP_LOGI(TAG, "%s  no pitch           conf %.2f  rms %.3f%s",
                 NOTE_NAME[status.target], r->confidence, r->rms, clip);
    }
}

// ---------------------------------------------------------------- main loop

void tuner_task(void *arg)
{
    static float analysis_buf[WINDOW_SIZE];
    uint16_t raw[AUDIO_FRAME_SAMPLES];
    float samples[AUDIO_FRAME_SAMPLES];
    bool clipped_since_last = false;

    ESP_ERROR_CHECK(esp_task_wdt_add(NULL));  // a hang here resets the chip; STBY pull-down stops the motor
    window_reset(&window);
    publish();
    ESP_LOGI(TAG, "string %s (keys: 1-6 string, m next, a arm, s stop, j/k jog, r stream, x stop, d display)",
             NOTE_NAME[status.target]);

    for (;;) {
        esp_task_wdt_reset();
        handle_commands();

        bool clipped;
        int n = audio_read(raw, AUDIO_FRAME_SAMPLES, &clipped);
        stream_samples(raw, n);
        for (int i = 0; i < n; i++) {
            samples[i] = raw_to_sample(raw[i]);
        }
        window_push(&window, samples, n);
        clipped_since_last |= clipped;

        // Live encoder count for the viewer (turn the magnet disc by hand to test the encoder).
        static int sent_count;
        int count = motor_encoder_count();
        if (count != sent_count) {
            stream_encoder(count);
            sent_count = count;
        }

        if (status.state == STATE_IN_TUNE && now_ms() - attempt.in_tune_ms >= IN_TUNE_SHOW_MS) {
            finish_in_tune();
            publish();
        }

        if (window_ready(&window)) {
            window_copy(&window, analysis_buf);
            reading_t r = analyze_window(analysis_buf, status.target);
            update_status(&r);
            if (status.state == STATE_LISTEN) {
                listen(&r);  // may move the motor (blocking)
            }
            publish();
            if (stream_active()) {
                stream_reading(status.target, &r, clipped_since_last);  // every window, for the viewer
            } else if (r.signal) {
                log_reading(&r, clipped_since_last);                     // human-readable, only when plucked
            }
            clipped_since_last = false;
        }
    }
}
