#include <math.h>
#include <string.h>
#include "glow_core.h"
#include "glow_internal.h"

static const float BAND_LO[3] = {20, 250, 2000};
static const float BAND_HI[3] = {250, 2000, 8000};

glow_rgb_t glow_hsv_to_rgb(float h, float s, float v) {
    h -= floorf(h);
    s = fminf(fmaxf(s, 0.0f), 1.0f);
    v = fminf(fmaxf(v, 0.0f), 1.0f);
    float hh = h * 6.0f; int i = (int)hh; float f = hh - (float)i;
    float p = v * (1 - s), q = v * (1 - s * f), t = v * (1 - s * (1 - f));
    float r, g, b;
    switch (i % 6) {
        case 0: r = v; g = t; b = p; break;
        case 1: r = q; g = v; b = p; break;
        case 2: r = p; g = v; b = t; break;
        case 3: r = p; g = q; b = v; break;
        case 4: r = t; g = p; b = v; break;
        default: r = v; g = p; b = q; break;
    }
    glow_rgb_t o = {(uint8_t)lroundf(r * 255), (uint8_t)lroundf(g * 255), (uint8_t)lroundf(b * 255)};
    return o;
}

float glow_rms(const float *frame, int n) {
    double sum = 0;
    for (int i = 0; i < n; i++) sum += (double)frame[i] * frame[i];
    return n ? sqrtf((float)(sum / n)) : 0.0f;
}

float glow_band_energy(const float *mags, int n, float sample_rate, float lo, float hi) {
    float e = 0, df = sample_rate / (float)n;
    for (int k = 0; k <= n / 2; k++) {
        float f = (float)k * df;
        if (f >= lo && f < hi) e += mags[k];
    }
    return e;
}

void glow_analyzer_init(glow_analyzer_t *a, float sample_rate) {
    memset(a, 0, sizeof *a);
    a->sample_rate = sample_rate;
    for (int i = 0; i < 3; i++) a->peaks[i] = PEAK_FLOOR;
    a->loud_peak = NOISE_GATE;
}

glow_rgb_t glow_analyzer_step(glow_analyzer_t *a, float rms, const float *mags, int n) {
    float target[3] = {0, 0, 0};
    if (rms >= NOISE_GATE) {
        float norm[3], top = 0;
        for (int i = 0; i < 3; i++) {
            float e = glow_band_energy(mags, n, a->sample_rate, BAND_LO[i], BAND_HI[i]);
            float p = a->peaks[i] * PEAK_DECAY;
            if (e > p) p = e;
            if (p < PEAK_FLOOR) p = PEAK_FLOOR;
            a->peaks[i] = p;
            norm[i] = e / p;
            if (norm[i] > top) top = norm[i];
        }
        float lp = a->loud_peak * PEAK_DECAY;
        if (rms > lp) lp = rms;
        if (lp < NOISE_GATE) lp = NOISE_GATE;
        a->loud_peak = lp;
        float loud = rms / lp; if (loud > 1) loud = 1;
        float scale = MIN_LEVEL + (1 - MIN_LEVEL) * loud;
        float t[3], tmin = 1e9f, tmax = 0;
        for (int i = 0; i < 3; i++) { t[i] = top > 0 ? norm[i] / top : 0; if (t[i] < tmin) tmin = t[i]; }
        for (int i = 0; i < 3; i++) { t[i] -= SAT_BOOST * tmin; if (t[i] > tmax) tmax = t[i]; }
        float div = tmax > SAT_FLOOR ? tmax : SAT_FLOOR;
        for (int i = 0; i < 3; i++) target[i] = (t[i] / div) * scale;
    }
    uint8_t out[3];
    for (int i = 0; i < 3; i++) {
        float k = target[i] > a->level[i] ? ATTACK : RELEASE;
        a->level[i] += k * (target[i] - a->level[i]);
        float l = a->level[i]; if (l > 1) l = 1; if (l < 0) l = 0;
        out[i] = a->level[i] < 0.01f ? 0 : (uint8_t)lroundf(powf(l, GAMMA) * 255.0f);
    }
    glow_rgb_t c = {out[0], out[1], out[2]};
    return c;
}

glow_rgb_t glow_analyzer_process(glow_analyzer_t *a, const float *frame, int n) {
    static float mags[GLOW_MAX_N / 2 + 1];
    float rms = glow_rms(frame, n);
    glow_fft_magnitudes(frame, n, mags);
    return glow_analyzer_step(a, rms, mags, n);
}
