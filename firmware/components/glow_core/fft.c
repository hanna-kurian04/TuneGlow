#include <math.h>
#include "glow_core.h"

static float re[GLOW_MAX_N], im[GLOW_MAX_N];

void glow_fft_magnitudes(const float *frame, int n, float *mags) {
    /* Hann window + bit-reversal copy */
    int bits = 0;
    while ((1 << bits) < n) bits++;
    for (int i = 0; i < n; i++) {
        int j = 0;
        for (int b = 0; b < bits; b++) if (i & (1 << b)) j |= 1 << (bits - 1 - b);
        float w = 0.5f - 0.5f * cosf(2.0f * (float)M_PI * (float)i / (float)n);  /* periodic Hann (numpy.hanning differs by a hair) */
        re[j] = frame[i] * w;
        im[j] = 0.0f;
    }
    for (int len = 2; len <= n; len <<= 1) {
        float ang = -2.0f * (float)M_PI / (float)len;
        for (int k = 0; k < len / 2; k++) {
            float wr = cosf(ang * (float)k), wi = sinf(ang * (float)k);
            for (int i = k; i < n; i += len) {
                int j = i + len / 2;
                float tr = re[j] * wr - im[j] * wi, ti = re[j] * wi + im[j] * wr;
                re[j] = re[i] - tr; im[j] = im[i] - ti;
                re[i] += tr;        im[i] += ti;
            }
        }
    }
    for (int k = 0; k <= n / 2; k++) mags[k] = sqrtf(re[k] * re[k] + im[k] * im[k]) / (float)n;
}
