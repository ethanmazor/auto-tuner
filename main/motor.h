#pragma once

// Gearmotor on a TB6612FNG (A and B channels in parallel) with a quadrature encoder on PCNT.
// 4550 encoder counts per output revolution. DESIGN.md §6.

typedef enum {
    MOVE_DONE,        // reached the target count (then braked; overshoot shows in `moved`)
    MOVE_CANCELLED,   // stop_requested() (Arm pressed)
    MOVE_STALL,       // no encoder counts for STALL_MS
    MOVE_WRONG_WAY,   // encoder counted the other way: motor or encoder wires swapped
    MOVE_TIMEOUT,     // took longer than MOVE_TIMEOUT_MS
    MOVE_TEST,        // motor_test() finished (no encoder checks)
} move_status_t;

typedef struct {
    move_status_t status;
    int moved;        // encoder counts actually moved, measured after braking
    int elapsed_ms;   // motor on time, from start until braking began
} move_result_t;

void motor_init(void);

// Move `counts` encoder counts (sign = direction) at MOTOR_DUTY, brake at the target, then switch
// the driver off. Blocks until done (≈ 0.5 s for 1000 counts). Positive counts drive IN1 high.
move_result_t motor_move(int counts);

// Bench test: drive for `ms` milliseconds (sign = direction, |ms| ≤ 1000) at MOTOR_DUTY with NO encoder
// checks, then brake. `moved` reports what the encoder saw. Tells "motor doesn't turn" apart from
// "encoder doesn't count". Still stops on stop_requested().
move_result_t motor_test(int ms);

// Encoder count right now. Cleared at the start of each move; between moves it follows the shaft,
// so turning the magnet disc by hand should change it.
int motor_encoder_count(void);

const char *move_status_name(move_status_t status);  // short text, also used as the fault reason
