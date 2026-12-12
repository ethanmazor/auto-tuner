#pragma once

// Pins and hardware constants. Audio-analysis constants (gate, YIN threshold) live in
// components/tuner_core/include/analysis.h and tuning policy in tuning.h, so the host
// tests use the same values. Values marked "est." are replaced by measurements.

#include "notes.h"

// ---------------------------------------------------------------- pins (DESIGN.md §3)
#define PIN_PIEZO        4   // ADC1_CH3

// Swapped in firmware (yellow A wire is on GPIO5, white B on GPIO6) so that positive motor
// commands (IN1 high) count up.
#define PIN_ENC_A        6
#define PIN_ENC_B        5
#define PIN_MOTOR_IN1    15
#define PIN_MOTOR_IN2    16
#define PIN_MOTOR_PWM    17
#define PIN_MOTOR_STBY   18

// 1.54" 240x240 IPS LCD, ST7789. The module labels SPI clock "SCL" and MOSI "SDA".
#define PIN_LCD_SCL      12
#define PIN_LCD_SDA      11
#define PIN_LCD_CS       10
#define PIN_LCD_DC       14
#define PIN_LCD_RST      21

// 5-way nav switch: each contact connects its pin to the switch's common (GND) when pressed.
// Active-low with internal pull-ups. Up and down are not used.
#define PIN_NAV_LEFT     39  // previous string
#define PIN_NAV_RIGHT    40  // next string
#define PIN_NAV_PUSH     41  // arm / cancel

// ---------------------------------------------------------------- audio
#define AUDIO_FRAME_SAMPLES 256  // samples per ADC read (32 ms at 8 kHz)
#define CLIP_LOW            50   // raw codes outside 50…4045 count as clipping
#define CLIP_HIGH           4045

// ---------------------------------------------------------------- motor (DESIGN.md §6)
#define MOTOR_PWM_HZ        20000  // above hearing
#define MOTOR_SUPPLY_V      5.0f   // VM supply: 5 V USB power bank (bench: 6.0 V supply)
#define MOTOR_RATED_V       6.0f   // Pololu HPCB 6 V
// Always full drive: the 5 V supply is below the motor's 6 V rating, so 100 % is safe and gives the
// most torque. Do not raise MOTOR_SUPPLY_V above MOTOR_RATED_V without lowering this.
#define MOTOR_DUTY          1.0f
_Static_assert(MOTOR_DUTY * MOTOR_SUPPLY_V <= MOTOR_RATED_V, "motor would run above its rated voltage");
#define MOVE_POLL_MS        5      // encoder check interval during a move
#define BRAKE_MS            100    // short brake after a move, then the driver is switched off
#define BRAKE_LEAD_COUNTS   30     /* est. — brake this early; bench (no load): +28…+36 counts coast */
#define STALL_MS            100    // no encoder counts this long with the motor on → stall
#define MOVE_TIMEOUT_MS     3000   // backstop; a full 1140-count move takes well under 1 s
#define WRONG_WAY_COUNTS    50     // encoder counting against the command → wiring fault
#define JOG_COUNTS          100    // serial keys j / k
#define TEST_MAX_MS         1000   // longest open-loop test drive (T<ms> command)

// ---------------------------------------------------------------- tuning (per string)
// +1 if positive motor counts tighten the string. 3+3 headstock: bass and treble side are mirrored.
static const int TIGHTEN_SIGN[NUM_STRINGS] = {+1, +1, +1, +1, +1, +1};  /* est. — confirm on guitar */

// Cents per encoder count, per string. Measure each with the viewer's Calibrate panel.
// 0.1 is deliberately on the high side (string physics suggests ~0.05 high E … ~0.1 low E), so before
// calibration the first moves come out too small rather than too big.
static const float K_CENTS_PER_COUNT[NUM_STRINGS] = {0.1f, 0.1f, 0.1f, 0.1f, 0.1f, 0.1f};  /* est. */

// ---------------------------------------------------------------- tuning loop timing (DESIGN.md §5)
#define ONSET_SKIP_MS       600    // ignore readings this long after a pluck starts (attack pitch glide)
#define SETTLE_MS           300    /* est. — ignore audio this long after a move (motor vibration) */
#define IDLE_TIMEOUT_MS     20000  // armed with no signal this long → IDLE
#define IN_TUNE_SHOW_MS     2000   // show IN TUNE this long, then advance to the next string and go IDLE

// ---------------------------------------------------------------- tasks
#define TUNER_TASK_STACK    8192
#define TUNER_TASK_PRIO     10
#define TUNER_TASK_CORE     1

#define UI_TASK_STACK       4096
#define UI_TASK_PRIO        2
#define UI_TASK_CORE        0
