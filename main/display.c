// 1.54" 240x240 ST7789 LCD over SPI, using ESP-IDF's esp_lcd driver. Draws the cents meter, target note
// and status word, and sends each frame in bands of rows over SPI with DMA.

#include "display.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#include "config.h"
#include "driver/spi_master.h"
#include "esp_heap_caps.h"
#include "esp_lcd_io_spi.h"
#include "esp_lcd_panel_io.h"
#include "esp_lcd_panel_ops.h"
#include "esp_lcd_panel_st7789.h"
#include "fonts.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "tuning.h"  // IN_TUNE_CENTS: green inside the same band the tuner stops in

#define LCD_SIZE        240
#define LCD_SPI_HZ      (40 * 1000 * 1000)
#define LCD_BAND_ROWS   40   // the SPI driver sends the frame in chunks of this many rows

// Layout (pixels).
#define METER_Y         42   // track center line
#define METER_X_ZERO    120  // 0 cents
#define METER_PX_PER_CENT 2  // ±50 cents → x 20…220
#define METER_RANGE     50
#define TRACK_HALF      2    // track is 4 px thick
#define NEEDLE_WIDTH    8
#define NEEDLE_HALF_H   20
#define NOTE_BASELINE   184
#define OCTAVE_GAP      6
#define STATUS_BASELINE 226


static esp_lcd_panel_handle_t panel;
static SemaphoreHandle_t frame_sent;
static uint16_t *fb;  // RGB565, panel set to little-endian so no byte swapping is needed

// ---------------------------------------------------------------- colors

static uint16_t rgb(int r, int g, int b)
{
    return (uint16_t)(((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3));
}

#define WHITE   rgb(255, 255, 255)
#define GRAY    rgb(140, 140, 140)
#define DARK    rgb(70, 70, 70)
#define RED     rgb(255, 60, 60)

// Green within the in-tune band (±5 cents), then hue from green (120°) to red (0°) at ±50 cents.
// brightness 0…1 dims the color (the track is drawn dimmer than the needle).
static uint16_t cents_color(float cents, float brightness)
{
    float off = fabsf(cents);
    float hue = off <= IN_TUNE_CENTS ? 120.0f
              : 120.0f * (1.0f - fminf(1.0f, (off - IN_TUNE_CENTS) / (METER_RANGE - IN_TUNE_CENTS)));
    float r = hue >= 60.0f ? (120.0f - hue) / 60.0f : 1.0f;
    float g = hue >= 60.0f ? 1.0f : hue / 60.0f;
    return rgb((int)(255 * r * brightness), (int)(255 * g * brightness), 0);
}

// Mix fg over bg; alpha 0…255.
static uint16_t blend(uint16_t bg, uint16_t fg, int alpha)
{
    int r = (bg >> 11) + (((fg >> 11) - (bg >> 11)) * alpha) / 255;
    int g = ((bg >> 5) & 0x3F) + ((((fg >> 5) & 0x3F) - ((bg >> 5) & 0x3F)) * alpha) / 255;
    int b = (bg & 0x1F) + (((fg & 0x1F) - (bg & 0x1F)) * alpha) / 255;
    return (uint16_t)((r << 11) | (g << 5) | b);
}

// ---------------------------------------------------------------- drawing into fb

static void fill_rect(int x0, int y0, int x1, int y1, uint16_t color)  // inclusive-exclusive
{
    for (int y = y0 < 0 ? 0 : y0; y < y1 && y < LCD_SIZE; y++) {
        for (int x = x0 < 0 ? 0 : x0; x < x1 && x < LCD_SIZE; x++) {
            fb[y * LCD_SIZE + x] = color;
        }
    }
}

// Vertical bar with round ends, centered on x.
static void fill_capsule(int x, int y0, int y1, int width, uint16_t color)
{
    float r = width / 2.0f;
    for (int y = y0; y < y1; y++) {
        float dy = 0;  // distance into a rounded end
        if (y < y0 + r) dy = y0 + r - (y + 0.5f);
        if (y >= y1 - r) dy = (y + 0.5f) - (y1 - r);
        float half = dy > 0 ? sqrtf(fmaxf(0, r * r - dy * dy)) : r;
        fill_rect((int)lroundf(x - half), y, (int)lroundf(x + half), y + 1, color);
    }
}

static const glyph_t *find_glyph(const font_t *font, char ch)
{
    for (int i = 0; i < font->count; i++) {
        if (font->glyphs[i].ch == ch) return &font->glyphs[i];
    }
    return NULL;
}

// Draw one glyph with its pen at (x, baseline). Returns the advance.
static int draw_glyph(const font_t *font, char ch, int x, int baseline, uint16_t color)
{
    const glyph_t *g = find_glyph(font, ch);
    if (!g) return 0;
    const uint8_t *alpha = font->alpha + g->offset;
    for (int row = 0; row < g->height; row++) {
        int y = baseline + g->top + row;
        if (y < 0 || y >= LCD_SIZE) continue;
        for (int col = 0; col < g->width; col++) {
            int px = x + g->left + col;
            int a = alpha[row * g->width + col];
            if (a == 0 || px < 0 || px >= LCD_SIZE) continue;
            uint16_t *p = &fb[y * LCD_SIZE + px];
            *p = a == 255 ? color : blend(*p, color, a);
        }
    }
    return g->advance;
}

static int text_width(const font_t *font, const char *text)
{
    int width = 0;
    for (; *text; text++) {
        const glyph_t *g = find_glyph(font, *text);
        if (g) width += g->advance;
    }
    return width;
}

static void draw_text_centered(const font_t *font, const char *text, int baseline, uint16_t color)
{
    int x = (LCD_SIZE - text_width(font, text)) / 2;
    for (; *text; text++) {
        x += draw_glyph(font, *text, x, baseline, color);
    }
}

// ---------------------------------------------------------------- screen parts

static int needle_x(float cents)
{
    float c = fmaxf(-METER_RANGE, fminf(METER_RANGE, cents));
    return METER_X_ZERO + (int)lroundf(c * METER_PX_PER_CENT);
}

static void draw_meter(const status_t *s)
{
    // Dim gradient track, one column per pixel.
    int x_min = METER_X_ZERO - METER_RANGE * METER_PX_PER_CENT;
    int x_max = METER_X_ZERO + METER_RANGE * METER_PX_PER_CENT;
    for (int x = x_min; x <= x_max; x++) {
        float cents = (float)(x - METER_X_ZERO) / METER_PX_PER_CENT;
        fill_rect(x, METER_Y - TRACK_HALF, x + 1, METER_Y + TRACK_HALF, cents_color(cents, 0.35f));
    }
    // Ticks: tall at 0, short at ±25 and ±50.
    fill_rect(METER_X_ZERO - 1, METER_Y - 12, METER_X_ZERO + 1, METER_Y + 12, GRAY);
    for (int c = -50; c <= 50; c += 25) {
        if (c == 0) continue;
        int x = needle_x((float)c);
        fill_rect(x - 1, METER_Y - 6, x + 1, METER_Y + 6, DARK);
    }
    if (s->has_reading) {
        fill_capsule(needle_x(s->cents), METER_Y - NEEDLE_HALF_H, METER_Y + NEEDLE_HALF_H,
                     NEEDLE_WIDTH, cents_color(s->cents, 1.0f));
    }
}

// Letter large, octave digit small to its right; the pair is centered on its visible ink.
static void draw_note(const status_t *s)
{
    char letter = NOTE_NAME[s->target][0], octave = NOTE_NAME[s->target][1];
    const glyph_t *gl = find_glyph(&FONT_NOTE, letter);
    const glyph_t *go = find_glyph(&FONT_OCTAVE, octave);
    if (!gl || !go) return;
    uint16_t color = s->state == STATE_IN_TUNE ? cents_color(0, 1.0f) : WHITE;
    int ink_left = (LCD_SIZE - (gl->width + OCTAVE_GAP + go->width)) / 2;
    draw_glyph(&FONT_NOTE, letter, ink_left - gl->left, NOTE_BASELINE, color);
    draw_glyph(&FONT_OCTAVE, octave, ink_left + gl->width + OCTAVE_GAP - go->left, NOTE_BASELINE, color);
}

static void draw_status(const status_t *s)
{
    char text[32];
    uint16_t color = GRAY;
    switch (s->state) {
    case STATE_IDLE:    snprintf(text, sizeof text, "PUSH TO TUNE"); break;
    case STATE_MOVE:    snprintf(text, sizeof text, "TUNING"); break;
    case STATE_IN_TUNE: snprintf(text, sizeof text, "IN TUNE"); color = cents_color(0, 1.0f); break;
    case STATE_FAULT:   snprintf(text, sizeof text, "%s", s->fault ? s->fault : "FAULT"); color = RED; break;
    case STATE_LISTEN:
        snprintf(text, sizeof text, "%s", s->signal == SIGNAL_QUIET    ? "PLUCK"
                                        : s->signal == SIGNAL_NO_PITCH ? "NO PITCH"
                                                                       : "LISTENING");
        break;
    }
    draw_text_centered(&FONT_STATUS, text, STATUS_BASELINE, color);
}

// ---------------------------------------------------------------- panel

static bool on_frame_sent(esp_lcd_panel_io_handle_t io, esp_lcd_panel_io_event_data_t *event, void *ctx)
{
    BaseType_t woken = pdFALSE;
    xSemaphoreGiveFromISR(frame_sent, &woken);
    return woken == pdTRUE;
}

static void send_frame(void)
{
    ESP_ERROR_CHECK(esp_lcd_panel_draw_bitmap(panel, 0, 0, LCD_SIZE, LCD_SIZE, fb));
    xSemaphoreTake(frame_sent, portMAX_DELAY);  // fb must not change while DMA reads it
}

void display_init(void)
{
    frame_sent = xSemaphoreCreateBinary();
    fb = heap_caps_calloc(LCD_SIZE * LCD_SIZE, sizeof(uint16_t), MALLOC_CAP_DMA | MALLOC_CAP_INTERNAL);
    assert(fb);

    spi_bus_config_t bus = {
        .sclk_io_num = PIN_LCD_SCL,
        .mosi_io_num = PIN_LCD_SDA,
        .miso_io_num = -1,
        .quadwp_io_num = -1,
        .quadhd_io_num = -1,
        .max_transfer_sz = LCD_SIZE * LCD_BAND_ROWS * sizeof(uint16_t),
    };
    ESP_ERROR_CHECK(spi_bus_initialize(SPI2_HOST, &bus, SPI_DMA_CH_AUTO));

    esp_lcd_panel_io_handle_t io;
    esp_lcd_panel_io_spi_config_t io_cfg = {
        .cs_gpio_num = PIN_LCD_CS,
        .dc_gpio_num = PIN_LCD_DC,
        .spi_mode = 0,
        .pclk_hz = LCD_SPI_HZ,
        .trans_queue_depth = 10,
        .on_color_trans_done = on_frame_sent,
        .lcd_cmd_bits = 8,
        .lcd_param_bits = 8,
    };
    ESP_ERROR_CHECK(esp_lcd_new_panel_io_spi((esp_lcd_spi_bus_handle_t)SPI2_HOST, &io_cfg, &io));

    esp_lcd_panel_dev_config_t panel_cfg = {
        .reset_gpio_num = PIN_LCD_RST,
        .rgb_ele_order = LCD_RGB_ELEMENT_ORDER_RGB,   // BGR if red and blue look swapped
        .data_endian = LCD_RGB_DATA_ENDIAN_LITTLE,    // fb holds native uint16_t
        .bits_per_pixel = 16,
    };
    ESP_ERROR_CHECK(esp_lcd_new_panel_st7789(io, &panel_cfg, &panel));
    ESP_ERROR_CHECK(esp_lcd_panel_reset(panel));
    ESP_ERROR_CHECK(esp_lcd_panel_init(panel));
    ESP_ERROR_CHECK(esp_lcd_panel_invert_color(panel, true));  // IPS panels need inversion
    send_frame();                                               // black, before turning it on
    ESP_ERROR_CHECK(esp_lcd_panel_disp_on_off(panel, true));
}

// ---------------------------------------------------------------- update

// Everything that changes what is on screen.
typedef struct {
    tuner_state_t state;
    string_id_t target;
    signal_t signal;
    int needle;  // x, or -1 for no needle
    const char *fault;
} view_t;

void display_update(const status_t *s)
{
    static view_t shown = {.needle = -2};  // forces the first draw
    view_t now = {s->state, s->target, s->signal, s->has_reading ? needle_x(s->cents) : -1, s->fault};
    if (now.state == shown.state && now.target == shown.target && now.signal == shown.signal &&
        now.needle == shown.needle && now.fault == shown.fault) {
        return;
    }
    shown = now;

    memset(fb, 0, LCD_SIZE * LCD_SIZE * sizeof(uint16_t));
    draw_meter(s);
    draw_note(s);
    draw_status(s);
    send_frame();
}
