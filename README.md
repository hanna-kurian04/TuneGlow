# Tune Glow

LEDs that glow in different colors to match the music they hear.

Bass lights up **red**, mids **green**, treble **blue**, and real music blends them into every color in between. There are two versions that share the same idea:

| Version | Runs on | Mic | LEDs |
|---|---|---|---|
| **Python** (this folder) | Laptop | Laptop mic | ASUS laptop keyboard backlight |
| **Firmware** ([firmware/](firmware/)) | ESP32-S3 | Analog mic on GPIO18 | 12-LED ring, 10-LED strip, 1 status LED (WS2812) |

## How it works

1. Take about 50 ms of microphone audio.
2. Run an FFT and measure the energy in three bands: bass (20-250 Hz), mids (250-2000 Hz), treble (2000-8000 Hz).
3. Normalize each band against its own recent peak (auto-gain), so it works at any volume.
4. Boost the contrast between bands so a flat sound never looks white.
5. Smooth the result and send it to the LEDs.

## Effects

| Effect | Look |
|---|---|
| `bands` (default) | Bass/mids/treble map to red/green/blue |
| `beat` | Same colors, flashing bright on every bass hit and fading between hits |
| `mood` | Calm music glows soft amber; intense music glows vivid red and magenta |

## Python version (laptop keyboard)

Requires Python 3.10+, a microphone, and an ASUS laptop whose keyboard backlight is exposed at `/sys/class/leds/asus::kbd_backlight` (tested on a TUF Gaming A15; the keyboard is a single color zone). No root needed.

```bash
pip install -r requirements.txt
python main.py                          # keyboard, "bands" effect
python main.py --effect beat            # flash on bass hits
python main.py --effect mood            # calm amber -> intense magenta
python main.py --output console         # preview colors in the terminal (no keyboard needed)
python main.py --device 2               # pick a different mic (see: python -m sounddevice)
```

Press Ctrl+C to quit. The keyboard returns to white (its previous color can't be read back).

## ESP32-S3 firmware

Stand-alone: the board listens with its own mic and needs no laptop. See [firmware/README.md](firmware/README.md) for wiring, building and flashing.

```bash
. ~/esp/esp-idf-v5.2.5/export.sh
cd firmware
idf.py menuconfig                       # Tune Glow: effect, brightness, mic gain, quiet gate
idf.py -p /dev/ttyACM0 flash monitor
```

- On every boot it calibrates for about 2 seconds: **keep the room quiet** (the LEDs show white). It measures the resting mic level and noise, and ignores anything at or below it.
- While quiet, the LEDs stay on with a dim blue idle glow.
- The ring shows the effect color, the strip shows a 10-band spectrum (bass to treble), and the status LED mirrors the ring.
- The log over USB prints the raw mic median, noise and output color about twice a second.

## Project layout

```
main.py, audio.py, analyzer.py, effects.py, colors.py   Python app
leds/                                                    LED outputs (keyboard, console)
tests/                                                   Python tests   (pytest)
firmware/components/glow_core/                           FFT, analyzer, effects in plain C
firmware/host_test/                                      C tests that run on the laptop (make)
firmware/main/                                           ESP-IDF app: ADC mic + WS2812 output
docs/superpowers/                                        design docs and plans
calibration.json                                         quiet-room mic baseline measured on the board
```

## Tests

```bash
python -m pytest                        # Python: analyzer, effects, LED outputs
make -C firmware/host_test              # C core, with address/undefined-behavior sanitizers
```

## Known issue

The ESP32 mic reads about 50 counts out of 4095 with a lot of noise and does not react to sound, where a powered analog mic should rest near 2000 (about 1.65 V). Check the mic module's 3V3, GND and OUT→GPIO18 wiring before tuning sensitivity.

## Adding another LED output

Implement `set_color((r, g, b))` and `close()` in a new file under `leds/` (see `leds/keyboard.py`), then add it to the `--output` choices in `main.py`.
