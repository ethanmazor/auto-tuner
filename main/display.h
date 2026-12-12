#pragma once

#include "shared.h"

// 1.54" 240x240 ST7789 LCD: cents meter, target note, one status word (DESIGN.md §7 Display).

void display_init(void);

// Redraw if anything visible changed since the last call. Blocks ~25 ms while a frame is sent.
void display_update(const status_t *status);
