#include <math.h>
#include "glow_core.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "glow_core.h"

#define SR 20000.0f
#define N 1024
static int failures, checks;
#define CHECK(c) do { checks++; if (!(c)) { failures++; printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #c); } } while (0)

static void sine(float *f, float freq, float amp, long start_frame) {
    for (int k = 0; k < N; k++)
        f[k] = (float)(amp * sin(2.0 * M_PI * freq * (double)(start_frame * N + k) / SR));
}
static glow_rgb_t feed_an(glow_analyzer_t *a, float freq, float amp, int frames, long start) {
    float f[N]; glow_rgb_t o = {0, 0, 0};
    for (int i = 0; i < frames; i++) { sine(f, freq, amp, start + i); o = glow_analyzer_process(a, f, N); }
    return o;
}
static glow_rgb_t feed_fx(glow_effect_state_t *s, float freq, float amp, int frames, long start) {
    float f[N]; glow_rgb_t o = {0, 0, 0};
    for (int i = 0; i < frames; i++) { sine(f, freq, amp, start + i); o = glow_effect_process(s, f, N, NULL); }
    return o;
}
static int mx(glow_rgb_t c) { int m = c.r; if (c.g > m) m = c.g; if (c.b > m) m = c.b; return m; }

static void test_hsv(void) {
    glow_rgb_t c = glow_hsv_to_rgb(0, 1, 1);          CHECK(c.r == 255 && c.g == 0 && c.b == 0);
    c = glow_hsv_to_rgb(1.0f / 3, 1, 1);              CHECK(c.r == 0 && c.g == 255 && c.b == 0);
    c = glow_hsv_to_rgb(0, 1, 0);                     CHECK(c.r == 0 && c.g == 0 && c.b == 0);
}
static void test_fft_peak_bin(void) {
    float f[N], m[N / 2 + 1]; sine(f, 1000.0f, 0.5f, 0);
    glow_fft_magnitudes(f, N, m);
    int best = 0; for (int i = 1; i <= N / 2; i++) if (m[i] > m[best]) best = i;
    CHECK(abs(best - (int)lroundf(1000.0f * N / SR)) <= 1);
}
static void test_bands_colors(void) {
    glow_analyzer_t a; glow_rgb_t c;
    glow_analyzer_init(&a, SR); c = feed_an(&a, 150, 0.5f, 20, 0);   CHECK(c.r > c.g && c.r > c.b);
    glow_analyzer_init(&a, SR); c = feed_an(&a, 800, 0.5f, 20, 0);   CHECK(c.g > c.r && c.g > c.b);
    glow_analyzer_init(&a, SR); c = feed_an(&a, 3000, 0.5f, 20, 0);  CHECK(c.b > c.r && c.b > c.g);
}
static void test_mix(void) {
    glow_analyzer_t a; glow_analyzer_init(&a, SR);
    float f1[N], f2[N]; glow_rgb_t c = {0, 0, 0};
    for (int i = 0; i < 30; i++) {
        sine(f1, 120, 0.4f, i); sine(f2, 5000, 0.4f, i);
        for (int k = 0; k < N; k++) f1[k] += f2[k];
        c = glow_analyzer_process(&a, f1, N);
    }
    CHECK(c.r > 100 && c.b > 100 && c.g < (c.r < c.b ? c.r : c.b));
}
static void test_silence_and_clipping(void) {
    glow_analyzer_t a; glow_analyzer_init(&a, SR);
    float z[N]; memset(z, 0, sizeof z);
    glow_rgb_t c = {1, 1, 1};
    for (int i = 0; i < 10; i++) c = glow_analyzer_process(&a, z, N);
    CHECK(c.r == 0 && c.g == 0 && c.b == 0);
    float sq[N]; for (int k = 0; k < N; k++) sq[k] = (k % 50 < 25) ? 1.0f : -1.0f;
    for (int i = 0; i < 20; i++) c = glow_analyzer_process(&a, sq, N);   /* uint8: just must not crash */
    CHECK(mx(c) <= 255);
}
static void test_loud_then_quiet_and_spike(void) {
    glow_analyzer_t a; glow_analyzer_init(&a, SR);
    glow_rgb_t loud = feed_an(&a, 440, 0.5f, 20, 0);
    glow_rgb_t quiet = feed_an(&a, 440, 0.05f, 20, 20);
    CHECK(mx(loud) > mx(quiet));
    glow_analyzer_init(&a, SR);
    feed_an(&a, 300, 0.9f, 3, 0);
    glow_rgb_t s = feed_an(&a, 300, 0.05f, 100, 3);
    CHECK(mx(s) > 80);
}
static void test_beat(void) {
    glow_effect_state_t s; glow_effect_init(&s, GLOW_BEAT, SR);
    int before = mx(feed_fx(&s, 80, 0.02f, 40, 0));
    int kick = mx(feed_fx(&s, 80, 0.6f, 1, 40));
    int later = mx(feed_fx(&s, 80, 0.02f, 10, 41));
    CHECK(kick > before + 60);
    CHECK(later < kick - 60);
    glow_effect_init(&s, GLOW_BEAT, SR);
    feed_fx(&s, 80, 0.3f, 40, 0);
    int lo = 255, hi = 0;
    for (int i = 0; i < 20; i++) { int v = mx(feed_fx(&s, 80, 0.3f, 1, 40 + i)); if (v < lo) lo = v; if (v > hi) hi = v; }
    CHECK(hi - lo < 40);
    glow_effect_init(&s, GLOW_BEAT, SR);
    glow_rgb_t z = feed_fx(&s, 80, 0.0f, 10, 0);
    CHECK(z.r == 0 && z.g == 0 && z.b == 0);
}
static void test_mood(void) {
    glow_effect_state_t s; glow_effect_init(&s, GLOW_MOOD, SR);
    feed_fx(&s, 300, 0.5f, 150, 0);
    glow_rgb_t loud = feed_fx(&s, 300, 0.5f, 1, 150);
    glow_rgb_t calm = feed_fx(&s, 300, 0.02f, 400, 151);
    CHECK(calm.r >= calm.g && calm.g > calm.b);
    CHECK(loud.b > loud.g);
    CHECK(calm.r != loud.r || calm.g != loud.g || calm.b != loud.b);
    glow_effect_init(&s, GLOW_MOOD, SR);
    glow_rgb_t z = feed_fx(&s, 300, 0.0f, 10, 0);
    CHECK(z.r == 0 && z.g == 0 && z.b == 0);
}
static void test_spectrum(void) {
    glow_effect_state_t s; glow_effect_init(&s, GLOW_BANDS, SR);
    float f[N]; uint8_t sp[GLOW_SPECTRUM_LEDS][3];
    for (int i = 0; i < 20; i++) { sine(f, 3000, 0.5f, i); glow_effect_process(&s, f, N, sp); }
    int low = 0, high = 0;
    for (int i = 0; i < 4; i++) { int m = sp[i][0] > sp[i][1] ? sp[i][0] : sp[i][1]; if (sp[i][2] > m) m = sp[i][2]; low += m; }
    for (int i = 6; i < 10; i++) { int m = sp[i][0] > sp[i][1] ? sp[i][0] : sp[i][1]; if (sp[i][2] > m) m = sp[i][2]; high += m; }
    CHECK(high > low + 100);
    float z[N]; memset(z, 0, sizeof z);
    glow_effect_init(&s, GLOW_BANDS, SR);
    glow_effect_process(&s, z, N, sp);
    int sum = 0; for (int i = 0; i < GLOW_SPECTRUM_LEDS; i++) sum += sp[i][0] + sp[i][1] + sp[i][2];
    CHECK(sum == 0);
}

static void test_noise_not_white(void) {
    glow_analyzer_t a; glow_analyzer_init(&a, SR);
    unsigned seed = 12345; float f[N]; int bad = 0;
    for (int i = 0; i < 40; i++) {
        for (int k = 0; k < N; k++) { seed = seed * 1664525u + 1013904223u; f[k] = ((float)(seed >> 8) / 8388608.0f - 1.0f) * 0.1f; }
        glow_rgb_t c = glow_analyzer_process(&a, f, N);
        int hi = mx(c), lo = c.r < c.g ? (c.r < c.b ? c.r : c.b) : (c.g < c.b ? c.g : c.b);
        if (hi > 150 && lo > 0.7f * hi) bad++;
    }
    CHECK(bad == 0);
}
static void test_bass_mid_yellow(void) {
    glow_analyzer_t a; glow_analyzer_init(&a, SR);
    float f1[N], f2[N]; glow_rgb_t c = {0, 0, 0};
    for (int i = 0; i < 30; i++) {
        sine(f1, 120, 0.4f, i); sine(f2, 900, 0.4f, i);
        for (int k = 0; k < N; k++) f1[k] += f2[k];
        c = glow_analyzer_process(&a, f1, N);
    }
    CHECK(c.r > 100 && c.g > 100 && c.b < (c.r < c.g ? c.r : c.g) / 2);
}

int main(void) {
    test_noise_not_white(); test_bass_mid_yellow();
    test_hsv(); test_fft_peak_bin(); test_bands_colors(); test_mix(); test_silence_and_clipping();
    test_loud_then_quiet_and_spike(); test_beat(); test_mood(); test_spectrum();
    printf("%d checks, %d failures\n", checks, failures);
    return failures ? 1 : 0;
}
