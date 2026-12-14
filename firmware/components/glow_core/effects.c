#include <math.h>
#include <string.h>
#include "glow_core.h"
#include "glow_internal.h"

#define BASS_LO 20.0f
#define BASS_HI 150.0f
#define BEAT_RATIO 1.8f
#define BEAT_MIN 0.002f
#define BEAT_COOLDOWN 7
#define FLASH_DECAY 0.78f
#define FLASH_FLOOR 0.35f

#define MOOD_SLOW 0.02f
#define MOOD_FAST 0.5f
#define MOOD_PEAK_DECAY 0.999f
#define AMBER_HUE 0.11f
#define MAGENTA_HUE 0.90f

#define SPEC_LO 40.0f
#define SPEC_HI 8000.0f

void glow_effect_init(glow_effect_state_t *s, glow_effect_t kind, float sample_rate) {
    memset(s, 0, sizeof *s);
    s->kind = kind;
    s->sample_rate = sample_rate;
    glow_analyzer_init(&s->analyzer, sample_rate);
    s->mood_peak = NOISE_GATE;
    s->spec_peak = PEAK_FLOOR;
}

static glow_rgb_t beat(glow_effect_state_t *s, float rms, const float *mags, int n) {
    glow_rgb_t base = glow_analyzer_step(&s->analyzer, rms, mags, n);
    float bass = rms >= NOISE_GATE ? glow_band_energy(mags, n, s->sample_rate, BASS_LO, BASS_HI) : 0.0f;
    if (s->cooldown > 0) s->cooldown--;
    if (bass > BEAT_MIN && bass > BEAT_RATIO * s->beat_avg && s->cooldown == 0) {
        s->flash = 1.0f; s->cooldown = BEAT_COOLDOWN;
    } else {
        s->flash *= FLASH_DECAY;
    }
    s->beat_avg += 0.1f * (bass - s->beat_avg);
    float gain = FLASH_FLOOR + (1 - FLASH_FLOOR) * s->flash;
    float r = base.r * gain, g = base.g * gain, b = base.b * gain;
    glow_rgb_t o = {(uint8_t)fminf(lroundf(r), 255), (uint8_t)fminf(lroundf(g), 255), (uint8_t)fminf(lroundf(b), 255)};
    return o;
}

static glow_rgb_t mood(glow_effect_state_t *s, float rms) {
    float level = 0;
    if (rms >= NOISE_GATE) {
        float p = s->mood_peak * MOOD_PEAK_DECAY;
        s->mood_peak = rms > p ? rms : p;
        level = rms / s->mood_peak; if (level > 1) level = 1;
    }
    s->mood += MOOD_SLOW * (level - s->mood);
    s->pulse += MOOD_FAST * (level - s->pulse);
    glow_rgb_t black = {0, 0, 0};
    if (s->pulse < 0.02f) return black;
    float hue = AMBER_HUE + (MAGENTA_HUE - 1.0f - AMBER_HUE) * s->mood;
    float sat = 0.55f + 0.45f * s->mood;
    float val = (0.35f + 0.65f * s->pulse) * (0.6f + 0.4f * s->mood);
    return glow_hsv_to_rgb(hue, sat, val);
}

static void spectrum(glow_effect_state_t *s, float rms, const float *mags, int n,
                     uint8_t out[GLOW_SPECTRUM_LEDS][3]) {
    float e[GLOW_SPECTRUM_LEDS], top = 0;
    for (int i = 0; i < GLOW_SPECTRUM_LEDS; i++) {
        float lo = SPEC_LO * powf(SPEC_HI / SPEC_LO, (float)i / GLOW_SPECTRUM_LEDS);
        float hi = SPEC_LO * powf(SPEC_HI / SPEC_LO, (float)(i + 1) / GLOW_SPECTRUM_LEDS);
        e[i] = rms >= NOISE_GATE ? glow_band_energy(mags, n, s->sample_rate, lo, hi) : 0.0f;
        if (e[i] > top) top = e[i];
    }
    if (rms >= NOISE_GATE) {
        float p = s->spec_peak * PEAK_DECAY;
        if (top > p) p = top;
        if (p < PEAK_FLOOR) p = PEAK_FLOOR;
        s->spec_peak = p;
    }
    for (int i = 0; i < GLOW_SPECTRUM_LEDS; i++) {
        float target = rms >= NOISE_GATE ? e[i] / s->spec_peak : 0.0f;
        float k = target > s->spec_level[i] ? ATTACK : RELEASE;
        s->spec_level[i] += k * (target - s->spec_level[i]);
        float l = s->spec_level[i]; if (l > 1) l = 1;
        if (l < 0.01f) { out[i][0] = out[i][1] = out[i][2] = 0; continue; }
        glow_rgb_t c = glow_hsv_to_rgb(0.75f * (float)i / (GLOW_SPECTRUM_LEDS - 1), 1.0f, powf(l, GAMMA));
        out[i][0] = c.r; out[i][1] = c.g; out[i][2] = c.b;
    }
}

glow_rgb_t glow_effect_process(glow_effect_state_t *s, const float *frame, int n,
                               uint8_t spec_out[GLOW_SPECTRUM_LEDS][3]) {
    static float mags[GLOW_MAX_N / 2 + 1];
    float rms = glow_rms(frame, n);
    glow_fft_magnitudes(frame, n, mags);
    if (spec_out) spectrum(s, rms, mags, n, spec_out);
    switch (s->kind) {
        case GLOW_BEAT: return beat(s, rms, mags, n);
        case GLOW_MOOD: return mood(s, rms);
        default:        return glow_analyzer_step(&s->analyzer, rms, mags, n);
    }
}
