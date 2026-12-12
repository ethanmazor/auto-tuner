#pragma once

#include <stdint.h>

// Anti-aliased fonts for the display, pre-rendered by tools/make_fonts.py into fonts.c.
// Each glyph is an 8-bit alpha bitmap (0 = background, 255 = full text color).

typedef struct {
    char ch;
    uint8_t width, height;  // bitmap size; 0 for a space
    int16_t left;           // bitmap x relative to the pen position
    int16_t top;            // bitmap y relative to the baseline (negative = above it)
    uint8_t advance;        // pen movement to the next character
    uint32_t offset;        // start of the bitmap in font_t.alpha
} glyph_t;

typedef struct {
    const glyph_t *glyphs;
    int count;
    const uint8_t *alpha;
    int cap_height;         // height of a capital letter in pixels
} font_t;

extern const font_t FONT_NOTE;    // note letters A B D E G, ~100 px
extern const font_t FONT_OCTAVE;  // octave digits 2 3 4, ~40 px
extern const font_t FONT_STATUS;  // capitals, digits and : + - . for status words, ~16 px
