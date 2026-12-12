// Piezo input. Runs ADC1 in continuous (DMA) mode at 8 kHz, 12 bits, using ESP-IDF's esp_adc
// continuous-mode driver, and hands raw samples to tuner_task.

#include "audio.h"

#include "analysis.h"
#include "config.h"
#include "esp_adc/adc_continuous.h"
#include "esp_check.h"

#define BYTES_PER_RESULT SOC_ADC_DIGI_RESULT_BYTES

static adc_continuous_handle_t adc;
static adc_channel_t piezo_channel;

void audio_init(void)
{
    adc_unit_t unit;
    ESP_ERROR_CHECK(adc_continuous_io_to_channel(PIN_PIEZO, &unit, &piezo_channel));

    adc_continuous_handle_cfg_t handle_cfg = {
        .max_store_buf_size = 8 * AUDIO_FRAME_SAMPLES * BYTES_PER_RESULT,  // 256 ms of slack
        .conv_frame_size = AUDIO_FRAME_SAMPLES * BYTES_PER_RESULT,
        .flags.flush_pool = 1,  // if we fall behind, drop old audio instead of stalling
    };
    ESP_ERROR_CHECK(adc_continuous_new_handle(&handle_cfg, &adc));

    adc_digi_pattern_config_t pattern = {
        .atten = ADC_ATTEN_DB_12,
        .channel = piezo_channel,
        .unit = unit,
        .bit_width = ADC_BITWIDTH_12,
    };
    adc_continuous_config_t cfg = {
        .pattern_num = 1,
        .adc_pattern = &pattern,
        .sample_freq_hz = SAMPLE_RATE_HZ,
        .conv_mode = ADC_CONV_SINGLE_UNIT_1,
    };
    ESP_ERROR_CHECK(adc_continuous_config(adc, &cfg));
    ESP_ERROR_CHECK(adc_continuous_start(adc));
}

int audio_read(uint16_t *raw, int max, bool *clipped)
{
    static uint8_t bytes[AUDIO_FRAME_SAMPLES * BYTES_PER_RESULT];
    static adc_continuous_data_t parsed[AUDIO_FRAME_SAMPLES];

    if (max > AUDIO_FRAME_SAMPLES) {
        max = AUDIO_FRAME_SAMPLES;
    }

    uint32_t num_bytes = 0;
    esp_err_t err = adc_continuous_read(adc, bytes, max * BYTES_PER_RESULT, &num_bytes, ADC_MAX_DELAY);
    if (err != ESP_OK) {
        return 0;
    }

    uint32_t num_parsed = 0;
    ESP_ERROR_CHECK(adc_continuous_parse_data(adc, bytes, num_bytes, parsed, &num_parsed));

    int n = 0;
    *clipped = false;
    for (uint32_t i = 0; i < num_parsed; i++) {
        if (!parsed[i].valid || parsed[i].channel != piezo_channel) {
            continue;
        }
        uint16_t value = (uint16_t)parsed[i].raw_data;
        if (value < CLIP_LOW || value > CLIP_HIGH) {
            *clipped = true;
        }
        raw[n++] = value;
    }
    return n;
}

void audio_flush(void)
{
    // The driver can only flush while stopped.
    ESP_ERROR_CHECK(adc_continuous_stop(adc));
    ESP_ERROR_CHECK(adc_continuous_flush_pool(adc));
    ESP_ERROR_CHECK(adc_continuous_start(adc));
}
