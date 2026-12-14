#pragma once
#include "glow_core.h"

/* Constants ported from analyzer.py / effects.py */
#define NOISE_GATE 0.003f
#define PEAK_FLOOR 1e-4f
#define PEAK_DECAY 0.98f
#define GAMMA 0.6f
#define SAT_BOOST 1.0f
#define SAT_FLOOR 0.5f
#define MIN_LEVEL 0.25f
#define ATTACK 0.7f
#define RELEASE 0.2f

float glow_rms(const float *frame, int n);
float glow_band_energy(const float *mags, int n, float sample_rate, float lo, float hi);
