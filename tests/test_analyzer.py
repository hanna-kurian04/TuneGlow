import numpy as np
from colors import hsv_to_rgb, centroid_to_hue
from analyzer import Analyzer

SR = 44100
N = 2048


def sine(freq, amp, n=N, phase_frames=0):
    t = (np.arange(n) + phase_frames * n) / SR
    return (amp * np.sin(2 * np.pi * freq * t)).astype(np.float32)


def feed(an, freq, amp, frames=20):
    rgb = None
    for i in range(frames):
        rgb = an.process(sine(freq, amp, phase_frames=i))
    return rgb


def test_hsv_primary_colors():
    assert hsv_to_rgb(0, 1, 1) == (255, 0, 0)
    assert hsv_to_rgb(1 / 3, 1, 1) == (0, 255, 0)
    assert hsv_to_rgb(0, 1, 0) == (0, 0, 0)


def test_centroid_to_hue_monotonic_and_clamped():
    assert centroid_to_hue(50) == 0.0
    assert centroid_to_hue(10000) == 0.75
    assert centroid_to_hue(200) < centroid_to_hue(2000)


def test_low_tone_is_red_high_tone_is_blue_ish():
    r, g, b = feed(Analyzer(SR), 150, 0.5)
    assert r > g and r > b
    r, g, b = feed(Analyzer(SR), 3000, 0.5)
    assert b > r


def test_louder_is_brighter():
    an = Analyzer(SR)
    loud = feed(an, 440, 0.5)
    quiet = feed(an, 440, 0.05)  # auto-gain: quiet is relative to the recent peak
    assert max(loud) > max(quiet)


def test_silence_fades_dark_no_nan():
    an = Analyzer(SR)
    feed(an, 440, 0.5)
    rgb = None
    for _ in range(80):
        rgb = an.process(np.zeros(N, dtype=np.float32))
    assert max(rgb) < 20


def test_clipping_in_range():
    an = Analyzer(SR)
    sq = np.where(np.arange(N) % 50 < 25, 1.0, -1.0).astype(np.float32)
    for _ in range(20):
        rgb = an.process(sq)
    assert all(isinstance(c, int) and 0 <= c <= 255 for c in rgb)


def test_mid_tone_is_green():
    r, g, b = feed(Analyzer(SR), 800, 0.5)
    assert g > r and g > b


def test_mixed_bass_and_treble_shows_both_red_and_blue():
    an = Analyzer(SR)
    for i in range(30):
        mix = sine(120, 0.4, phase_frames=i) + sine(5000, 0.4, phase_frames=i)
        rgb = an.process(mix)
    r, g, b = rgb
    assert r > 90 and b > 90 and g < min(r, b)


def test_steady_sound_stays_visible_after_a_loud_spike():
    an = Analyzer(SR)
    feed(an, 300, 0.9, frames=3)           # loud transient
    rgb = feed(an, 300, 0.05, frames=100)  # steady quiet music afterwards (~4s)
    assert max(rgb) > 80


def test_no_sound_is_black():
    an = Analyzer(SR)
    rgb = None
    for _ in range(10):
        rgb = an.process(np.zeros(N, dtype=np.float32))
    assert rgb == (0, 0, 0)


def _noise(seed, n=N, amp=0.1):
    return (np.random.default_rng(seed).uniform(-amp, amp, n)).astype(np.float32)


def test_broadband_noise_is_not_bright_white():
    an = Analyzer(SR)
    for i in range(40):
        r, g, b = an.process(_noise(i))
        assert not (max(r, g, b) > 150 and min(r, g, b) > 0.7 * max(r, g, b))


def test_bass_plus_mid_gives_yellowish():
    an = Analyzer(SR)
    for i in range(30):
        rgb = an.process(sine(120, 0.4, phase_frames=i) + sine(900, 0.4, phase_frames=i))
    r, g, b = rgb
    assert r > 100 and g > 100 and b < min(r, g) * 0.5
