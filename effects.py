import numpy as np

from analyzer import NOISE_GATE, Analyzer
from colors import hsv_to_rgb

BASS_HZ = (20, 150)
BEAT_RATIO = 1.8        # bass energy must exceed this x its running average
BEAT_MIN = 0.002        # ...and this absolute level
BEAT_COOLDOWN = 7       # frames (~0.3 s) between beats
FLASH_DECAY = 0.78      # flash level multiplier per frame
FLASH_FLOOR = 0.35      # brightness between beats

MOOD_SLOW = 0.02        # smoothing for the "intensity" of the music (~2 s)
MOOD_FAST = 0.5         # smoothing for per-beat pulsing
MOOD_PEAK_DECAY = 0.999  # slow auto-gain (~30 s) so calm vs loud is relative
AMBER_HUE = 0.11        # calm
MAGENTA_HUE = 0.90      # intense (hue goes amber -> red -> magenta)


class BandsEffect:
    """Bass/mids/treble -> red/green/blue."""

    def __init__(self, sample_rate: int = 44100):
        self._an = Analyzer(sample_rate)

    def process(self, frame):
        return self._an.process(frame)


class BeatEffect:
    """Band colors, flashing bright on each bass hit and fading between hits."""

    def __init__(self, sample_rate: int = 44100):
        self.sample_rate = sample_rate
        self._an = Analyzer(sample_rate)
        self._avg = 0.0
        self._flash = 0.0
        self._cool = 0

    def _bass_energy(self, frame: np.ndarray) -> float:
        spec = np.abs(np.fft.rfft(frame * np.hanning(frame.size))) / frame.size
        freqs = np.fft.rfftfreq(frame.size, 1.0 / self.sample_rate)
        return float(spec[(freqs >= BASS_HZ[0]) & (freqs < BASS_HZ[1])].sum())

    def process(self, frame):
        frame = np.asarray(frame, dtype=np.float64)
        base = self._an.process(frame)
        rms = float(np.sqrt(np.mean(frame ** 2))) if frame.size else 0.0
        bass = self._bass_energy(frame) if rms >= NOISE_GATE else 0.0

        self._cool = max(self._cool - 1, 0)
        if bass > BEAT_MIN and bass > BEAT_RATIO * self._avg and self._cool == 0:
            self._flash = 1.0
            self._cool = BEAT_COOLDOWN
        else:
            self._flash *= FLASH_DECAY
        self._avg += 0.1 * (bass - self._avg)

        gain = FLASH_FLOOR + (1 - FLASH_FLOOR) * self._flash
        return tuple(min(int(round(c * gain)), 255) for c in base)


class MoodEffect:
    """Calm music glows soft amber; intense music glows vivid red/magenta; still pulses a bit."""

    def __init__(self, sample_rate: int = 44100):
        self._peak = NOISE_GATE
        self._mood = 0.0
        self._pulse = 0.0

    def process(self, frame):
        frame = np.asarray(frame, dtype=np.float64)
        rms = float(np.sqrt(np.mean(frame ** 2))) if frame.size else 0.0
        if rms < NOISE_GATE:
            level = 0.0
        else:
            self._peak = max(rms, self._peak * MOOD_PEAK_DECAY)
            level = min(rms / self._peak, 1.0)
        self._mood += MOOD_SLOW * (level - self._mood)
        self._pulse += MOOD_FAST * (level - self._pulse)
        if self._pulse < 0.02:
            return (0, 0, 0)

        hue = (AMBER_HUE + (MAGENTA_HUE - 1.0 - AMBER_HUE) * self._mood) % 1.0
        sat = 0.55 + 0.45 * self._mood
        val = (0.35 + 0.65 * self._pulse) * (0.6 + 0.4 * self._mood)
        return hsv_to_rgb(hue, sat, val)


EFFECTS = {"bands": BandsEffect, "beat": BeatEffect, "mood": MoodEffect}


def make_effect(name: str, sample_rate: int = 44100):
    try:
        return EFFECTS[name](sample_rate)
    except KeyError:
        raise ValueError(f"unknown effect {name!r}; choose from {sorted(EFFECTS)}") from None
