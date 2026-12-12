#pragma once

#include <stdbool.h>

#include "notes.h"

// What the two tasks exchange:
//   ui_task → tuner_task: commands, through a queue.
//   tuner_task → ui_task: a status snapshot, copied under a short critical section.

typedef enum {
    STATE_IDLE,     // motor off, waiting for arm
    STATE_LISTEN,   // armed, collecting readings
    STATE_MOVE,     // motor moving
    STATE_IN_TUNE,  // string within the in-tune band
    STATE_FAULT,    // a safety check stopped the attempt
} tuner_state_t;

typedef enum {
    SIGNAL_QUIET,     // below the RMS gate: "PLUCK"
    SIGNAL_NO_PITCH,  // above the gate but no valid reading for 1 s: "NO PITCH"
    SIGNAL_OK,
} signal_t;

typedef struct {
    tuner_state_t state;
    string_id_t target;
    signal_t signal;
    bool has_reading;     // a valid reading in the last 0.5 s (or the last one before a move)
    float cents;          // that reading, positive = sharp
    const char *fault;    // reason shown in red in STATE_FAULT, e.g. "STALL"; ≤ 13 characters to fit
} status_t;

typedef enum {
    CMD_ARM,          // arm, or cancel when armed
    CMD_NEXT,         // next string (ignored while tuning)
    CMD_PREV,         // previous string (ignored while tuning)
    CMD_SELECT,       // select string `arg` (ignored while tuning)
    CMD_STREAM_ON,    // start the diagnostic stream
    CMD_STREAM_OFF,
    CMD_JOG,          // move the motor `arg` encoder counts (IDLE only, bench use)
    CMD_STOP,         // stop any move and go to IDLE (also clears a fault)
    CMD_TEST,         // open-loop test drive for `arg` ms, sign = direction (IDLE only, bench use)
} command_type_t;

const char *state_name(tuner_state_t state);  // "IDLE", "LISTEN", ...

typedef struct {
    command_type_t type;
    int arg;
} command_t;

void shared_init(void);

void status_publish(const status_t *status);  // tuner_task
status_t status_read(void);                   // ui_task

void command_send(command_t command);         // ui_task; drops the command if the queue is full
bool command_receive(command_t *command);     // tuner_task; never blocks

// Arm also means "stop now". command_send(CMD_ARM or CMD_STOP) raises this flag at once, so a motor
// move (which blocks tuner_task) can see it every 5 ms. tuner_task clears it when it handles the command.
bool stop_requested(void);
void stop_clear(void);
