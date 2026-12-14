#pragma once
#include <stdint.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

#ifdef __cplusplus
extern "C" {
#endif

#define GLOW_MAX_N 2048
#define GLOW_SPECTRUM_LEDS 10

typedef struct { uint8_t r, g, b; } glow_rgb_t;

/* Hann-windowed rFFT magnitudes, each divided by n. n: power of two <= GLOW_MAX_N.
 * mags must hold n/2+1 floats. */
void glow_fft_magnitudes(const float *frame, int n, float *mags);

typedef struct {
    float sample_rate;
    float peaks[3];
    float level[3];
    float loud_peak;
} glow_analyzer_t;

void glow_analyzer_init(glow_analyzer_t *a, float sample_rate);
/* Convenience: rms + fft + step. */
glow_rgb_t glow_analyzer_process(glow_analyzer_t *a, const float *frame, int n);
/* Lower-level: reuse precomputed rms and magnitudes (n/2+1 bins of an n-point frame). */
glow_rgb_t glow_analyzer_step(glow_analyzer_t *a, float rms, const float *mags, int n);

typedef enum { GLOW_BANDS = 0, GLOW_BEAT = 1, GLOW_MOOD = 2 } glow_effect_t;

typedef struct {
    glow_effect_t kind;
    float sample_rate;
    glow_analyzer_t analyzer;
    /* beat */
    float beat_avg, flash;
    int cooldown;
    /* mood */
    float mood_peak, mood, pulse;
    /* spectrum strip */
    float spec_peak;
    float spec_level[GLOW_SPECTRUM_LEDS];
} glow_effect_state_t;

void glow_effect_init(glow_effect_state_t *s, glow_effect_t kind, float sample_rate);
/* Processes one frame. main_out gets the effect color; spectrum (may be NULL) gets one
 * RGB per strip LED. */
glow_rgb_t glow_effect_process(glow_effect_state_t *s, const float *frame, int n,
                               uint8_t spectrum[GLOW_SPECTRUM_LEDS][3]);

glow_rgb_t glow_hsv_to_rgb(float h, float s, float v);

#ifdef __cplusplus
}
#endif
