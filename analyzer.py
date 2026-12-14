import numpy as np

# Frequency bands (Hz) mapped to color channels: bass -> red, mids -> green, treble -> blue.
BANDS = ((20, 250), (250, 2000), (2000, 8000))
NOISE_GATE = 0.003     # frame RMS below this counts as silence
PEAK_FLOOR = 1e-4      # minimum per-band auto-gain peak
PEAK_DECAY = 0.98      # per-frame decay of the per-band peak (~1.6 s half-life at 46 ms frames)
GAMMA = 0.6            # <1 lifts dim values so they are visible on the LEDs
SAT_BOOST = 1.0        # subtract this share of the weakest band so flat spectra don't look white
SAT_FLOOR = 0.5        # ...and never boost a nearly-flat spectrum back up to full brightness
MIN_LEVEL = 0.25       # brightness floor while sound is present
ATTACK = 0.7           # smoothing: higher = faster
RELEASE = 0.2


class Analyzer:
    """Turns audio frames into (r, g, b): bass -> red, mids -> green, treble -> blue."""

    def __init__(self, sample_rate: int = 44100):
        self.sample_rate = sample_rate
        self._peaks = np.full(3, PEAK_FLOOR)
        self._level = np.zeros(3)
        self._loud_peak = NOISE_GATE
        self._loud = 0.0

    def process(self, frame: np.ndarray) -> tuple[int, int, int]:
        frame = np.asarray(frame, dtype=np.float64)
        rms = float(np.sqrt(np.mean(frame ** 2))) if frame.size else 0.0

        if rms < NOISE_GATE:
            target = np.zeros(3)
            loud = 0.0
        else:
            spec = np.abs(np.fft.rfft(frame * np.hanning(frame.size))) / frame.size
            freqs = np.fft.rfftfreq(frame.size, 1.0 / self.sample_rate)
            energy = np.array([spec[(freqs >= lo) & (freqs < hi)].sum() for lo, hi in BANDS])
            self._peaks = np.maximum(np.maximum(energy, self._peaks * PEAK_DECAY), PEAK_FLOOR)
            norm = energy / self._peaks                      # each band 0..1
            top = norm.max()
            target = norm / top if top > 0 else np.zeros(3)  # strongest band -> full color
            target = target - SAT_BOOST * target.min()
            target = target / max(target.max(), SAT_FLOOR)
            self._loud_peak = max(rms, self._loud_peak * PEAK_DECAY, NOISE_GATE)
            loud = min(rms / self._loud_peak, 1.0)
            target = target * (MIN_LEVEL + (1 - MIN_LEVEL) * loud)

        k = np.where(target > self._level, ATTACK, RELEASE)
        self._level = self._level + k * (target - self._level)
        out = np.clip(self._level, 0.0, 1.0) ** GAMMA * 255
        out[self._level < 0.01] = 0
        r, g, b = (int(round(c)) for c in out)
        return r, g, b
