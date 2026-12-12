// 5-way nav switch. Reads the left, right and push inputs (internal pull-ups, active low) and
// debounces them in software. ui_task polls it every 10 ms.

#include "buttons.h"

#include <stdbool.h>

#include "config.h"
#include "driver/gpio.h"

#define DEBOUNCE_POLLS 3  // 30 ms of steady contact counts as a press

typedef struct {
    int pin;
    unsigned bit;
    int count;      // 0 = released … DEBOUNCE_POLLS = pressed
    bool pressed;
} button_t;

static button_t buttons[] = {
    {.pin = PIN_NAV_LEFT, .bit = BUTTON_LEFT},
    {.pin = PIN_NAV_RIGHT, .bit = BUTTON_RIGHT},
    {.pin = PIN_NAV_PUSH, .bit = BUTTON_PUSH},
};
#define NUM_BUTTONS (sizeof buttons / sizeof buttons[0])

void buttons_init(void)
{
    for (int i = 0; i < NUM_BUTTONS; i++) {
        gpio_config_t cfg = {
            .pin_bit_mask = 1ULL << buttons[i].pin,
            .mode = GPIO_MODE_INPUT,
            .pull_up_en = GPIO_PULLUP_ENABLE,
        };
        ESP_ERROR_CHECK(gpio_config(&cfg));
    }
}

unsigned buttons_poll(void)
{
    unsigned new_presses = 0;
    for (int i = 0; i < NUM_BUTTONS; i++) {
        button_t *b = &buttons[i];
        bool down = gpio_get_level(b->pin) == 0;  // active-low
        if (down && b->count < DEBOUNCE_POLLS) {
            b->count++;
        } else if (!down && b->count > 0) {
            b->count--;
        }
        if (!b->pressed && b->count == DEBOUNCE_POLLS) {
            b->pressed = true;
            new_presses |= b->bit;
        } else if (b->pressed && b->count == 0) {
            b->pressed = false;
        }
    }
    return new_presses;
}
