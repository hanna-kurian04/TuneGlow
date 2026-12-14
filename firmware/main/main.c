/* Tune Glow: analog mic (GPIO18 / ADC2_CH7) -> FFT -> WS2812 LEDs.
 * Pins: ring 12 LEDs GPIO36, external strip 10 LEDs GPIO4, status LED GPIO46. All GRB. */
#include <stdint.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include "esp_adc/adc_oneshot.h"
#include "esp_timer.h"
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
#define SAMPLE_RATE_HZ 16000
#define SAMPLE_PERIOD_US (1000000 / SAMPLE_RATE_HZ)
#define FRAME_SAMPLES 1024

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

/* ADC2 (GPIO18) cannot use DMA continuous mode on ESP32-S3, so sample with timed one-shot reads. */
static adc_oneshot_unit_handle_t adc_start(void) {
    adc_oneshot_unit_handle_t h = NULL;
    adc_oneshot_unit_init_cfg_t uc = {.unit_id = MIC_ADC_UNIT, .ulp_mode = ADC_ULP_MODE_DISABLE};
    ESP_ERROR_CHECK(adc_oneshot_new_unit(&uc, &h));
    adc_oneshot_chan_cfg_t cc = {.atten = ADC_ATTEN_DB_12, .bitwidth = ADC_BITWIDTH_DEFAULT};
    ESP_ERROR_CHECK(adc_oneshot_config_channel(h, MIC_ADC_CHANNEL, &cc));
    return h;
}

typedef struct { int median, min, max; float mean, ac_rms; } mic_stats_t;
static mic_stats_t stats;

static int cmp_u16(const void *a, const void *b) { return (int)*(const uint16_t *)a - (int)*(const uint16_t *)b; }

static void compute_stats(const float *raw, int n, bool with_median) {
    static uint16_t sorted[FRAME_SAMPLES];
    double sum = 0, sq = 0; int lo = 4095, hi = 0;
    for (int i = 0; i < n; i++) {
        int v = (int)raw[i]; sorted[i] = (uint16_t)v; sum += v;
        if (v < lo) lo = v;
        if (v > hi) hi = v;
    }
    double mean = sum / n;
    for (int i = 0; i < n; i++) sq += ((double)raw[i] - mean) * ((double)raw[i] - mean);
    stats.mean = (float)mean; stats.min = lo; stats.max = hi; stats.ac_rms = (float)sqrt(sq / n);
    if (with_median) { qsort(sorted, n, sizeof sorted[0], cmp_u16); stats.median = sorted[n / 2]; }
}

/* Fills frame[] with FRAME_SAMPLES mic samples in -1..1. Returns false if the frame should be skipped. */
static float actual_rate_hz = SAMPLE_RATE_HZ;

static bool read_frame(adc_oneshot_unit_handle_t adc, float *frame, bool with_median) {
    int64_t t0 = esp_timer_get_time(), next = t0;
    for (int i = 0; i < FRAME_SAMPLES; i++) {
        next += SAMPLE_PERIOD_US;
        while (esp_timer_get_time() < next) { }
        int v = 0;
        if (adc_oneshot_read(adc, MIC_ADC_CHANNEL, &v) != ESP_OK) return false;
        frame[i] = (float)v;
    }
    actual_rate_hz = (float)FRAME_SAMPLES * 1e6f / (float)(esp_timer_get_time() - t0);
    compute_stats(frame, FRAME_SAMPLES, with_median);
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
    adc_oneshot_unit_handle_t adc = adc_start();

    glow_effect_state_t fx;
    glow_effect_init(&fx, EFFECT, SAMPLE_RATE_HZ);
    ESP_LOGI(TAG, "Listening on GPIO18 (effect %d, max brightness %d)", (int)EFFECT, CONFIG_GLOW_MAX_BRIGHTNESS);

    static float frame[FRAME_SAMPLES];
    uint8_t spec[GLOW_SPECTRUM_LEDS][3];
    int n = 0;
    while (1) {
        bool log_now = (++n % 10) == 0;  /* ~0.5 s */
        if (!read_frame(adc, frame, log_now)) {
            ESP_LOGW(TAG, "ADC read failed, skipping frame");
            vTaskDelay(pdMS_TO_TICKS(10));
            continue;
        }
        glow_rgb_t c = glow_effect_process(&fx, frame, FRAME_SAMPLES, spec);
        if (log_now)
            ESP_LOGI(TAG, "mic raw: median=%d mean=%.1f min=%d max=%d ac_rms=%.1f counts rate=%.0fHz | rgb=(%d,%d,%d)",
                     stats.median, stats.mean, stats.min, stats.max, stats.ac_rms, actual_rate_hz, c.r, c.g, c.b);
        show_all(ring, RING_LEDS, c);
        show_all(status, STATUS_LEDS, c);
        for (int i = 0; i < STRIP_LEDS; i++) led_strip_set_pixel(strip, i, scale(spec[i][0]), scale(spec[i][1]), scale(spec[i][2]));
        led_strip_refresh(strip);
        vTaskDelay(1); /* let the idle task run (watchdog) */
    }
}
