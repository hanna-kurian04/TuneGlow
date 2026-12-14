# Tune Glow ESP32 Firmware — Design

## Intent
Port Tune Glow to the ESP32-S3 so the board listens with its own analog mic and drives its WS2812 LEDs with no laptop. Same behavior as the Python version (bands / beat / mood).

## Hardware (from the user's schematic, pins confirmed in ~/playcomputer/components/modules/PC/pc_components.hpp)
- Mic: analog electret+amp (MAX4466-class) OUT -> GPIO18 (ADC2_CH7), DC bias ~VCC/2.
- Eyes ring: 12x WS2812 (GRB) on GPIO36 (RMT, 10 MHz), 330 ohm series.
- External RGB: 10x WS2812 (GRB) on GPIO4.
- Status LED: 1x WS2812 (GRB) on GPIO46 (strapping pin: LED DIN must not pull it at boot).
- LEDs on 5 V with 3V3 data: recommend 74AHCT125 level shifter (hardware note, not code).

## Goals
- Mic -> ADC (continuous/DMA) -> FFT -> same bass/mid/treble color logic as `analyzer.py`, ~20 fps.
- Effects `bands`, `beat`, `mood`, chosen at build time (Kconfig), default `bands`.
- Ring shows the effect color; external strip shows a 10-band spectrum (one LED per slice, hue by frequency, brightness by energy); status LED mirrors the effect color. (Builder's proposal, easy to change.)
- All DSP/effect logic is plain C with no ESP-IDF dependency so it is unit-tested on the laptop with gcc.

## Non-goals
- No Wi-Fi/BLE/AWS, no changes to ~/playcomputer, no runtime effect switching UI, no laptop link.

## Constraints
- ESP-IDF 5.2.5 (~/esp/esp-idf-v5.2.5), target esp32s3, new project in `firmware/`.
- ADC2 is used, so Wi-Fi must stay off (ADC2 conflicts with Wi-Fi).
- Sample rate 20 kHz, 1024-sample frames (~51 ms), remove DC per frame, scale raw 12-bit to +-1.0 (/2048).
- led_strip driver via managed component `espressif/led_strip` (needs network on first build, or copy from ~/playcomputer/managed_components).

## Approaches
1. Analysis on ESP32, new ESP-IDF project (chosen by user).
2. Laptop analysis + USB serial (rejected by user: board mic unused).
3. MicroPython / add to playcomputer (rejected by user).

## Left to builder
FFT implementation (own radix-2 float FFT, no dependency), constants ported from analyzer.py/effects.py, task priorities, mic gain tuning on real hardware.
