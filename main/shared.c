// Data the two tasks share: the command queue (ui_task -> tuner_task), the status snapshot
// (tuner_task -> ui_task, copied under a short critical section) and the stop flag.

#include "shared.h"

#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"

static QueueHandle_t commands;
static status_t status;
static portMUX_TYPE status_lock = portMUX_INITIALIZER_UNLOCKED;

void shared_init(void)
{
    commands = xQueueCreate(8, sizeof(command_t));
    status = (status_t){.state = STATE_IDLE, .target = STR_E2, .signal = SIGNAL_QUIET};
}

const char *state_name(tuner_state_t state)
{
    switch (state) {
    case STATE_IDLE:    return "IDLE";
    case STATE_LISTEN:  return "LISTEN";
    case STATE_MOVE:    return "MOVE";
    case STATE_IN_TUNE: return "IN_TUNE";
    case STATE_FAULT:   return "FAULT";
    }
    return "?";
}

void status_publish(const status_t *s)
{
    taskENTER_CRITICAL(&status_lock);
    status = *s;
    taskEXIT_CRITICAL(&status_lock);
}

status_t status_read(void)
{
    taskENTER_CRITICAL(&status_lock);
    status_t copy = status;
    taskEXIT_CRITICAL(&status_lock);
    return copy;
}

static volatile bool stop_flag;

void command_send(command_t command)
{
    if (command.type == CMD_ARM || command.type == CMD_STOP) {
        stop_flag = true;
    }
    xQueueSend(commands, &command, 0);
}

bool stop_requested(void)
{
    return stop_flag;
}

void stop_clear(void)
{
    stop_flag = false;
}

bool command_receive(command_t *command)
{
    return xQueueReceive(commands, command, 0) == pdTRUE;
}
