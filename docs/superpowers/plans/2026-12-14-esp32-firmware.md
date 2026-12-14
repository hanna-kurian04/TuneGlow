# Tune Glow ESP32 Firmware Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** ESP32-S3 firmware that listens to the analog mic and glows the ring, strip and status LED to the music.

**Architecture:** Plain-C core (`glow_core`: FFT, analyzer, effects) tested on the laptop with gcc; a thin ESP-IDF app (`main`) does ADC capture and WS2812 output.

**Tech Stack:** ESP-IDF 5.2.5 (C), adc_continuous, espressif/led_strip, gcc for host tests.

**Spec:** docs/superpowers/specs/2026-12-14-esp32-firmware-design.md

## Global Constraints
- Pins: mic GPIO18 (ADC2_CH7), ring 12 LEDs GPIO36, strip 10 LEDs GPIO4, status 1 LED GPIO46; all WS2812 GRB.
- 20000 Hz sample rate, 1024-sample frames; no Wi-Fi; ~/playcomputer untouched.
- Core has no ESP-IDF includes; constants match analyzer.py/effects.py (bands 20-250/250-2000/2000-8000 Hz, NOISE_GATE 0.003, GAMMA 0.6, MIN_LEVEL 0.25).

## Review Focus
1. All-zero / DC-only frame: black output, no NaN.
2. Full-scale clipping frame: RGB stays 0..255.
3. ADC read timeout / overrun: skip the frame, no crash or stuck LEDs.
4. Mic stuck at a rail (disconnected): treated as silence/steady, not a strobe.
5. Boot with the GPIO46 LED connected: no boot failure (hardware note in README).

---

### Task 1: Host-testable core — FFT + band analyzer
**Files:** Create `firmware/components/glow_core/{include/glow_core.h,fft.c,analyzer.c}`, `firmware/host_test/test_core.c`, `firmware/host_test/Makefile`
**Interfaces:** Produces `typedef struct {uint8_t r,g,b;} glow_rgb_t;` `void glow_analyzer_init(glow_analyzer_t*, float sample_rate);` `glow_rgb_t glow_analyzer_process(glow_analyzer_t*, const float *frame, int n);` and `void glow_fft_magnitudes(const float *frame, int n, float *mags)` (Hann window, n power of 2, n/2+1 magnitudes /n).
- [ ] Write host tests mirroring tests/test_analyzer.py: 150 Hz -> r dominant, 800 Hz -> g, 3000 Hz -> b, bass+treble mix -> r,b > g, zeros -> (0,0,0), clipping in range, steady sound visible after a loud spike, loud then quiet is dimmer.
- [ ] Run `make -C firmware/host_test` — Expected: FAIL (missing sources).
- [ ] Implement FFT (iterative radix-2, float) and analyzer as a direct port of `analyzer.py`.
- [ ] Run tests — Expected: all PASS.

### Task 2: Core effects — beat and mood
**Files:** Create `firmware/components/glow_core/effects.c`; extend `glow_core.h`, `test_core.c`
**Interfaces:** `typedef enum {GLOW_BANDS, GLOW_BEAT, GLOW_MOOD} glow_effect_t;` `glow_effect_init(glow_effect_state_t*, glow_effect_t, float sr)`; `glow_rgb_t glow_effect_process(glow_effect_state_t*, const float *frame, int n)`; `void glow_spectrum10(const float *frame, int n, float sr, uint8_t out_rgb[10][3])` (10 log-spaced slices 40 Hz–8 kHz, hue red->violet, brightness by per-slice normalized energy).
- [ ] Write host tests mirroring tests/test_effects.py (beat flash then decay, no flash on steady sound, mood calm warm vs loud magenta-side, silence black, range) plus `spectrum10`: a 3 kHz tone lights the upper slices more than the lower ones.
- [ ] Run — Expected: FAIL. Implement as a port of `effects.py`. Run — Expected: PASS.

### Task 3: ESP-IDF app
**Files:** Create `firmware/{CMakeLists.txt,sdkconfig.defaults,README.md}`, `firmware/main/{CMakeLists.txt,idf_component.yml,Kconfig.projbuild,main.c}`
**Interfaces:** Consumes Tasks 1–2. Kconfig `GLOW_EFFECT` choice (bands default/beat/mood).
- [ ] Implement `main.c`: init ADC2_CH7 via `adc_continuous` (20 kHz, 12-bit), init three `led_strip` (RMT, 10 MHz, GRB, counts 12/10/1), loop: read 1024 samples (skip frame on timeout/overrun), subtract mean, /2048, `glow_effect_process` -> ring + status, `glow_spectrum10` -> strip, refresh.
- [ ] README: wiring summary, 74AHCT125 note, GPIO46 boot note, build/flash commands.
- [ ] Run `cd firmware && . ~/esp/esp-idf-v5.2.5/export.sh && idf.py set-target esp32s3 && idf.py build` — Expected: build succeeds.
- [ ] Re-run host tests — Expected: PASS.

### Task 4: Bring-up on the board (needs hardware, user present)
- [ ] `idf.py -p /dev/ttyACMx flash monitor`; confirm LEDs react to music; tune mic gain/NOISE_GATE constants with the user; record changes.
