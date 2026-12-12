#pragma once

#include <stdbool.h>
#include <stddef.h>

// USB serial console: logs and the diagnostic stream go out, single-key commands come in.

void serial_init(void);

// Return the next key pressed in the serial monitor, or -1 if none (never blocks).
int serial_getkey(void);

// Write a block of text. Returns false if the host did not take it within 50 ms
// (nobody is reading the port), so callers can stop streaming.
bool serial_write(const char *text, size_t len);
