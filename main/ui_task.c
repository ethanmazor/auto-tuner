// UI task (core 0). Turns nav-switch presses and serial keys into commands for tuner_task, and
// redraws the LCD from tuner_task's latest status snapshot.

#include "ui_task.h"

#include <ctype.h>
#include <stdbool.h>
#include <stdlib.h>

#include "buttons.h"
#include "config.h"
#include "display.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "serial.h"
#include "shared.h"
#include "tuning.h"

#define POLL_MS             10
#define DISPLAY_EVERY_POLLS 7   // ~15 Hz; display_update only redraws when something changed

static void send(command_type_t type, int arg)
{
    command_send((command_t){type, arg});
}

static bool display_paused = false;  // diagnostic: stops LCD traffic to check its effect on the audio

// Commands with a number, ended by a newline: J<counts> jog (e.g. "J-250"),
// T<ms> open-loop test drive (e.g. "T500").
static void finish_number_command(char command, const char *number)
{
    int value = atoi(number);
    if (command == 'J') {
        value = value > MAX_MOVE_COUNTS ? MAX_MOVE_COUNTS : value < -MAX_MOVE_COUNTS ? -MAX_MOVE_COUNTS : value;
        send(CMD_JOG, value);
    } else if (command == 'T') {
        value = value > TEST_MAX_MS ? TEST_MAX_MS : value < -TEST_MAX_MS ? -TEST_MAX_MS : value;
        send(CMD_TEST, value);
    }
}

// Serial keys: 1–6 select string, < / > (or m) previous / next string, a arm/cancel, s stop, j / k jog −/+,
// J<counts>⏎ jog, T<ms>⏎ test drive, r start / x stop the diagnostic stream, d pause/resume display.
static void handle_keys(void)
{
    static char command;   // 'J' or 'T' while its number is being typed, else 0
    static char number[8];
    static int length;

    int key;
    while ((key = serial_getkey()) >= 0) {
        if (command) {
            if (key == '\n' || key == '\r') {
                number[length] = '\0';
                finish_number_command(command, number);
                command = 0;
            } else if (length < (int)sizeof number - 1 && (isdigit(key) || key == '-' || key == '+')) {
                number[length++] = (char)key;
            } else {
                command = 0;  // malformed: ignore it
            }
            continue;
        }
        if (key == 'J' || key == 'T') { command = (char)key; length = 0; }
        else if (key >= '1' && key < '1' + NUM_STRINGS) send(CMD_SELECT, key - '1');
        else if (key == 'm' || key == '>') send(CMD_NEXT, 0);  // > / < = nav right / left
        else if (key == '<') send(CMD_PREV, 0);
        else if (key == 'a') send(CMD_ARM, 0);
        else if (key == 's') send(CMD_STOP, 0);
        else if (key == 'j') send(CMD_JOG, -JOG_COUNTS);
        else if (key == 'k') send(CMD_JOG, +JOG_COUNTS);
        else if (key == 'r') send(CMD_STREAM_ON, 0);
        else if (key == 'x') send(CMD_STREAM_OFF, 0);
        else if (key == 'd') {
            display_paused = !display_paused;
            ESP_LOGI("ui", "display updates %s", display_paused ? "paused" : "resumed");
        }
    }
}

void ui_task(void *arg)
{
    TickType_t last_wake = xTaskGetTickCount();
    int polls = 0;
    for (;;) {
        xTaskDelayUntil(&last_wake, pdMS_TO_TICKS(POLL_MS));

        unsigned pressed = buttons_poll();
        if (pressed & BUTTON_LEFT) send(CMD_PREV, 0);
        if (pressed & BUTTON_RIGHT) send(CMD_NEXT, 0);
        if (pressed & BUTTON_PUSH) send(CMD_ARM, 0);
        handle_keys();

        if (++polls >= DISPLAY_EVERY_POLLS && !display_paused) {
            polls = 0;
            status_t status = status_read();
            display_update(&status);
        }
    }
}
