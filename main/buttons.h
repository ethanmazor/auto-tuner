#pragma once

// 5-way nav switch (left, right, push), active-low with internal pull-ups.
// Call buttons_poll() every 10 ms; debounced in software.

enum {
    BUTTON_LEFT = 1 << 0,
    BUTTON_RIGHT = 1 << 1,
    BUTTON_PUSH = 1 << 2,
};

void buttons_init(void);

// Returns the buttons that became pressed since the last call (BUTTON_* bits), 0 if none.
unsigned buttons_poll(void);
