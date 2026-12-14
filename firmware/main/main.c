/* Tune Glow: analog mic (GPIO18 / ADC2_CH7) -> FFT -> WS2812 LEDs.
 * Pins: ring 12 LEDs GPIO36, external strip 10 LEDs GPIO4, status LED GPIO46. All GRB. */
#include <stdint.h>
#include <string.h>
#include "esp_adc/adc_continuous.h"
#include "esp_log.h"
#include "esp_check.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "led_strip.h"
#include "sdkconfig.h"
#include "glow_core.h"

static const char *TAG = "tune_glow";

#define MIC_ADC_UNIT ADC_UNIT_2
#define MIC_ADC_CHANNEL ADC_CHANNEL_7 /* GPIO18 */
#define SAMPLE_RATE_HZ 20000
#define FRAME_SAMPLES 1024
#define ADC_BYTES_PER_SAMPLE SOC_ADC_DIGI_RESULT_BYTES

#define RING_GPIO 36
#define RING_LEDS 12
#define STRIP_GPIO 4
#define STRIP_LEDS GLOW_SPECTRUM_LEDS
#define STATUS_GPIO 46
#define STATUS_LEDS 1
#define LED_RES_HZ (10 * 1000 * 1000)

#if CONFIG_GLOW_EFFECT_BEAT
#define EFFECT GLOW_BEAT
#elif CONFIG_GLOW_EFFECT_MOOD
#define EFFECT GLOW_MOOD
#else
#define EFFECT GLOW_BANDS
#endif

static led_strip_handle_t new_strip(int gpio, int count) {
    led_strip_config_t cfg = {
        .strip_gpio_num = gpio,
        .max_leds = count,
        .led_pixel_format = LED_PIXEL_FORMAT_GRB,
        .led_model = LED_MODEL_WS2812,
        .flags = {.invert_out = false},
    };
    led_strip_rmt_config_t rmt = {
        .clk_src = RMT_CLK_SRC_DEFAULT,
        .resolution_hz = LED_RES_HZ,
        .flags = {.with_dma = false},
    };
    led_strip_handle_t h = NULL;
    ESP_ERROR_CHECK(led_strip_new_rmt_device(&cfg, &rmt, &h));
    led_strip_clear(h);
    return h;
}

static inline uint8_t scale(uint8_t v) { return (uint8_t)(((uint32_t)v * CONFIG_GLOW_MAX_BRIGHTNESS + 127) / 255); }

static void show_all(led_strip_handle_t s, int count, glow_rgb_t c) {
    for (int i = 0; i < count; i++) led_strip_set_pixel(s, i, scale(c.r), scale(c.g), scale(c.b));
    led_strip_refresh(s);
}

static adc_continuous_handle_t adc_start(void) {
    adc_continuous_handle_t h = NULL;
    adc_continuous_handle_cfg_t hc = {
        .max_store_buf_size = FRAME_SAMPLES * ADC_BYTES_PER_SAMPLE * 4,
        .conv_frame_size = FRAME_SAMPLES * ADC_BYTES_PER_SAMPLE,
    };
    ESP_ERROR_CHECK(adc_continuous_new_handle(&hc, &h));
    adc_digi_pattern_config_t pat = {
        .atten = ADC_ATTEN_DB_12,
        .channel = MIC_ADC_CHANNEL,
        .unit = MIC_ADC_UNIT,
        .bit_width = ADC_BITWIDTH_12,
    };
    adc_continuous_config_t cfg = {
        .pattern_num = 1,
        .adc_pattern = &pat,
        .sample_freq_hz = SAMPLE_RATE_HZ,
        .conv_mode = ADC_CONV_SINGLE_UNIT_2,
        .format = ADC_DIGI_OUTPUT_FORMAT_TYPE2,
    };
    ESP_ERROR_CHECK(adc_continuous_config(h, &cfg));
    ESP_ERROR_CHECK(adc_continuous_start(h));
    return h;
}

/* Fills frame[] with FRAME_SAMPLES mic samples in -1..1. Returns false if the frame should be skipped. */
static bool read_frame(adc_continuous_handle_t adc, float *frame) {
    static uint8_t raw[FRAME_SAMPLES * ADC_BYTES_PER_SAMPLE];
    int got = 0;
    while (got < FRAME_SAMPLES) {
        uint32_t len = 0;
        esp_err_t err = adc_continuous_read(adc, raw, sizeof raw, &len, 200);
        if (err == ESP_ERR_TIMEOUT) return false;
        if (err != ESP_OK && err != ESP_ERR_INVALID_STATE) return false;
        for (uint32_t i = 0; i + ADC_BYTES_PER_SAMPLE <= len && got < FRAME_SAMPLES; i += ADC_BYTES_PER_SAMPLE) {
            adc_digi_output_data_t *p = (adc_digi_output_data_t *)&raw[i];
            if (p->type2.channel != MIC_ADC_CHANNEL) continue;
            frame[got++] = (float)p->type2.data;
        }
    }
    double mean = 0;
    for (int i = 0; i < FRAME_SAMPLES; i++) mean += frame[i];
    mean /= FRAME_SAMPLES;
    for (int i = 0; i < FRAME_SAMPLES; i++) {
        float v = ((frame[i] - (float)mean) / 2048.0f) * (CONFIG_GLOW_INPUT_GAIN / 100.0f);
        frame[i] = v > 1.0f ? 1.0f : (v < -1.0f ? -1.0f : v);
    }
    return true;
}

void app_main(void) {
    led_strip_handle_t ring = new_strip(RING_GPIO, RING_LEDS);
    led_strip_handle_t strip = new_strip(STRIP_GPIO, STRIP_LEDS);
    led_strip_handle_t status = new_strip(STATUS_GPIO, STATUS_LEDS);
    adc_continuous_handle_t adc = adc_start();

    glow_effect_state_t fx;
    glow_effect_init(&fx, EFFECT, SAMPLE_RATE_HZ);
    ESP_LOGI(TAG, "Listening on GPIO18 (effect %d, max brightness %d)", (int)EFFECT, CONFIG_GLOW_MAX_BRIGHTNESS);

    static float frame[FRAME_SAMPLES];
    uint8_t spec[GLOW_SPECTRUM_LEDS][3];
    while (1) {
        if (!read_frame(adc, frame)) {
            ESP_LOGW(TAG, "ADC read failed, skipping frame");
            vTaskDelay(pdMS_TO_TICKS(10));
            continue;
        }
        glow_rgb_t c = glow_effect_process(&fx, frame, FRAME_SAMPLES, spec);
        show_all(ring, RING_LEDS, c);
        show_all(status, STATUS_LEDS, c);
        for (int i = 0; i < STRIP_LEDS; i++) led_strip_set_pixel(strip, i, scale(spec[i][0]), scale(spec[i][1]), scale(spec[i][2]));
        led_strip_refresh(strip);
    }
}
