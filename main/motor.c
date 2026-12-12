// Gearmotor control. Drives the TB6612FNG (direction pins plus 20 kHz LEDC PWM) and counts the
// quadrature encoder with the PCNT peripheral. motor_move() turns a set number of encoder counts,
// braking early, and stops on a stall, a wrong-way turn or a timeout.

#include "motor.h"

#include "config.h"
#include "driver/gpio.h"
#include "driver/ledc.h"
#include "driver/pulse_cnt.h"
#include "esp_task_wdt.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "shared.h"

#define PWM_RESOLUTION LEDC_TIMER_10_BIT
#define PWM_MAX        ((1 << 10) - 1)
#define ENCODER_LIMIT  32767  // hardware counter range; each move clears it and moves ≤ 1140 counts

static pcnt_unit_handle_t encoder;

// ---------------------------------------------------------------- driver pins

static void set_duty(float duty)
{
    ESP_ERROR_CHECK(ledc_set_duty(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_0, (uint32_t)(duty * PWM_MAX)));
    ESP_ERROR_CHECK(ledc_update_duty(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_0));
}

// TB6612 truth table: IN1/IN2 = H/L forward, L/H reverse, H/H short brake, L/L coast.
static void set_inputs(int in1, int in2)
{
    gpio_set_level(PIN_MOTOR_IN1, in1);
    gpio_set_level(PIN_MOTOR_IN2, in2);
}

static void driver_off(void)
{
    set_duty(0);
    set_inputs(0, 0);
    gpio_set_level(PIN_MOTOR_STBY, 0);  // standby; the external pull-down keeps it there during reset
}

// ---------------------------------------------------------------- init

static void init_encoder(void)
{
    pcnt_unit_config_t unit_cfg = {.low_limit = -ENCODER_LIMIT, .high_limit = ENCODER_LIMIT};
    ESP_ERROR_CHECK(pcnt_new_unit(&unit_cfg, &encoder));
    pcnt_glitch_filter_config_t filter = {.max_glitch_ns = 1000};  // edges are ≥ 150 µs apart at full speed
    ESP_ERROR_CHECK(pcnt_unit_set_glitch_filter(encoder, &filter));

    // Full quadrature (4 counts per encoder cycle): each channel counts edges of one signal,
    // with the other signal's level deciding the direction.
    pcnt_chan_config_t a_cfg = {.edge_gpio_num = PIN_ENC_A, .level_gpio_num = PIN_ENC_B};
    pcnt_chan_config_t b_cfg = {.edge_gpio_num = PIN_ENC_B, .level_gpio_num = PIN_ENC_A};
    pcnt_channel_handle_t a, b;
    ESP_ERROR_CHECK(pcnt_new_channel(encoder, &a_cfg, &a));
    ESP_ERROR_CHECK(pcnt_new_channel(encoder, &b_cfg, &b));
    // The encoder has its own 10 kΩ pull-ups; these weak internal ones only keep a disconnected
    // wire from floating and turning motor noise into false counts.
    gpio_pullup_en(PIN_ENC_A);
    gpio_pullup_en(PIN_ENC_B);
    ESP_ERROR_CHECK(pcnt_channel_set_edge_action(a, PCNT_CHANNEL_EDGE_ACTION_DECREASE, PCNT_CHANNEL_EDGE_ACTION_INCREASE));
    ESP_ERROR_CHECK(pcnt_channel_set_level_action(a, PCNT_CHANNEL_LEVEL_ACTION_KEEP, PCNT_CHANNEL_LEVEL_ACTION_INVERSE));
    ESP_ERROR_CHECK(pcnt_channel_set_edge_action(b, PCNT_CHANNEL_EDGE_ACTION_INCREASE, PCNT_CHANNEL_EDGE_ACTION_DECREASE));
    ESP_ERROR_CHECK(pcnt_channel_set_level_action(b, PCNT_CHANNEL_LEVEL_ACTION_KEEP, PCNT_CHANNEL_LEVEL_ACTION_INVERSE));

    ESP_ERROR_CHECK(pcnt_unit_enable(encoder));
    ESP_ERROR_CHECK(pcnt_unit_clear_count(encoder));
    ESP_ERROR_CHECK(pcnt_unit_start(encoder));
}

void motor_init(void)
{
    gpio_config_t out = {
        .pin_bit_mask = (1ULL << PIN_MOTOR_IN1) | (1ULL << PIN_MOTOR_IN2) | (1ULL << PIN_MOTOR_STBY),
        .mode = GPIO_MODE_OUTPUT,
    };
    ESP_ERROR_CHECK(gpio_config(&out));

    ledc_timer_config_t timer = {
        .speed_mode = LEDC_LOW_SPEED_MODE,
        .duty_resolution = PWM_RESOLUTION,
        .timer_num = LEDC_TIMER_0,
        .freq_hz = MOTOR_PWM_HZ,
        .clk_cfg = LEDC_AUTO_CLK,
    };
    ESP_ERROR_CHECK(ledc_timer_config(&timer));
    ledc_channel_config_t channel = {
        .gpio_num = PIN_MOTOR_PWM,
        .speed_mode = LEDC_LOW_SPEED_MODE,
        .channel = LEDC_CHANNEL_0,
        .timer_sel = LEDC_TIMER_0,
        .duty = 0,
    };
    ESP_ERROR_CHECK(ledc_channel_config(&channel));

    driver_off();
    init_encoder();
}

// ---------------------------------------------------------------- moves

static int read_count(void)
{
    int count;
    ESP_ERROR_CHECK(pcnt_unit_get_count(encoder, &count));
    return count;
}

move_result_t motor_move(int counts)
{
    move_result_t result = {.status = MOVE_DONE};
    if (counts == 0) {
        return result;
    }
    int dir = counts > 0 ? 1 : -1;
    // Brake before the target so the coast after braking lands near it (never more than half the move).
    int lead = BRAKE_LEAD_COUNTS < counts * dir / 2 ? BRAKE_LEAD_COUNTS : counts * dir / 2;
    int stop_at = counts * dir - lead;

    ESP_ERROR_CHECK(pcnt_unit_clear_count(encoder));
    TickType_t start = xTaskGetTickCount();
    TickType_t last_progress = start;
    int best = 0;  // furthest progress so far in the commanded direction

    gpio_set_level(PIN_MOTOR_STBY, 1);
    set_inputs(dir > 0, dir < 0);
    set_duty(MOTOR_DUTY);

    for (;;) {
        vTaskDelay(pdMS_TO_TICKS(MOVE_POLL_MS));
        esp_task_wdt_reset();          // the caller (tuner_task) is watched; a move can take seconds
        int now = read_count() * dir;  // progress in the commanded direction
        TickType_t t = xTaskGetTickCount();

        if (now >= stop_at) break;  // close enough: the coast covers the rest
        if (stop_requested()) { result.status = MOVE_CANCELLED; break; }
        if (now < -WRONG_WAY_COUNTS) { result.status = MOVE_WRONG_WAY; break; }
        // Only real progress resets the stall timer: a count flickering ±1 (one encoder channel
        // dead, or noise) must not keep a stalled motor powered.
        if (now > best) {
            best = now;
            last_progress = t;
        } else if (t - last_progress >= pdMS_TO_TICKS(STALL_MS)) {
            result.status = MOVE_STALL;
            break;
        }
        if (t - start >= pdMS_TO_TICKS(MOVE_TIMEOUT_MS)) { result.status = MOVE_TIMEOUT; break; }
    }

    set_inputs(1, 1);  // short brake
    result.elapsed_ms = (int)((xTaskGetTickCount() - start) * portTICK_PERIOD_MS);
    vTaskDelay(pdMS_TO_TICKS(BRAKE_MS));
    driver_off();

    result.moved = read_count();  // after braking, so it includes the overshoot
    return result;
}

move_result_t motor_test(int ms)
{
    move_result_t result = {.status = MOVE_TEST};
    int dir = ms >= 0 ? 1 : -1;
    int duration = ms * dir > TEST_MAX_MS ? TEST_MAX_MS : ms * dir;

    ESP_ERROR_CHECK(pcnt_unit_clear_count(encoder));
    TickType_t start = xTaskGetTickCount();
    gpio_set_level(PIN_MOTOR_STBY, 1);
    set_inputs(dir > 0, dir < 0);
    set_duty(MOTOR_DUTY);

    while (xTaskGetTickCount() - start < pdMS_TO_TICKS(duration)) {
        vTaskDelay(pdMS_TO_TICKS(MOVE_POLL_MS));
        esp_task_wdt_reset();
        if (stop_requested()) { result.status = MOVE_CANCELLED; break; }
    }

    set_inputs(1, 1);
    result.elapsed_ms = (int)((xTaskGetTickCount() - start) * portTICK_PERIOD_MS);
    vTaskDelay(pdMS_TO_TICKS(BRAKE_MS));
    driver_off();
    result.moved = read_count();
    return result;
}

int motor_encoder_count(void)
{
    return read_count();
}

const char *move_status_name(move_status_t status)
{
    switch (status) {
    case MOVE_DONE:      return "DONE";
    case MOVE_CANCELLED: return "CANCELLED";
    case MOVE_STALL:     return "STALL";
    case MOVE_WRONG_WAY: return "ENCODER";
    case MOVE_TIMEOUT:   return "MOVE TIMEOUT";
    case MOVE_TEST:      return "TEST";
    }
    return "?";
}
