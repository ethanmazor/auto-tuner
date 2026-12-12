// Entry point. Initializes the peripherals (motor driver first, so it is switched off as early as
// possible), then starts the two FreeRTOS tasks: tuner_task on core 1 and ui_task on core 0.

#include "audio.h"
#include "buttons.h"
#include "config.h"
#include "display.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "motor.h"
#include "serial.h"
#include "shared.h"
#include "tuner_task.h"
#include "ui_task.h"

void app_main(void)
{
    motor_init();  // first, so the driver is switched off as early as possible
    serial_init();
    shared_init();
    audio_init();
    buttons_init();
    display_init();

    xTaskCreatePinnedToCore(tuner_task, "tuner", TUNER_TASK_STACK, NULL,
                            TUNER_TASK_PRIO, NULL, TUNER_TASK_CORE);
    xTaskCreatePinnedToCore(ui_task, "ui", UI_TASK_STACK, NULL,
                            UI_TASK_PRIO, NULL, UI_TASK_CORE);
}
