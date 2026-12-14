# Tune Glow — Design

## Intent
LEDs glow in different colors following the tune playing nearby. First target: the ASUS TUF A15 laptop keyboard RGB (single color zone) driven from the built-in mic, to validate the logic. Later target: ESP32 LED strip, via a new output module.

## Goals
- Mic audio -> color in real time (~20 fps), smooth, no flicker.
- Pitch/brightness of the sound sets hue; loudness sets brightness.
- LED output is swappable (keyboard now, ESP32 later) without touching audio/analysis code.

## Non-goals / anti-goals
- No ESP32 code, GUI, or audio-file playback yet.
- Must not need root. Must not leave the keyboard stuck dark/odd on exit.

## Constraints
- Python 3.10, numpy, sounddevice (only new dependency).
- Keyboard control: write `"1 0 R G B 0"` (save, mode=static, r, g, b, speed) to `/sys/class/leds/asus::kbd_backlight/kbd_rgb_mode` (world-writable, verified). Brightness file `brightness` (0-3). The mode file is write-only, so the original color cannot be read back: on exit we restore white.

## Approaches
1. Frequency-based color via FFT (chosen): spectral centroid -> hue, RMS -> brightness. Simple, instant, portable to ESP32.
2. Beat/tempo based: punchy but unreliable on a laptop mic, more tuning. Possible later add-on.
3. Mood/key based: most "tune-aware" but slow and hard to get right.

## Design
- `colors.py`: `hsv_to_rgb`, `centroid_to_hue`.
- `analyzer.py`: `Analyzer.process(frame) -> (r,g,b)`; spectral centroid, auto-gain (running peak with slow decay), exponential smoothing, fade to dim on silence.
- `leds/`: `LedOutput` protocol (`set_color`, `close`), `KeyboardLed`, `ConsoleLed`.
- `audio.py`: mic stream yielding mono float32 frames.
- `main.py`: wires them, `--output keyboard|console`, `--device`, Ctrl+C restores white.

## Left to builder
Exact smoothing constants, hue range endpoints (suggest low pitch = red, high = violet), frame size (suggest 2048 samples @ 44100 Hz).
