import numpy as np
import pytest
from effects import make_effect, EFFECTS

SR = 44100
N = 2048


def sine(freq, amp, i=0):
    t = (np.arange(N) + i * N) / SR
    return (amp * np.sin(2 * np.pi * freq * t)).astype(np.float32)


def run(effect, freq, amp, frames, start=0):
    rgb = None
    for i in range(frames):
        rgb = effect.process(sine(freq, amp, start + i))
    return rgb


def test_make_effect_names_and_unknown():
    assert set(EFFECTS) == {"bands", "beat", "mood"}
    for name in EFFECTS:
        assert len(make_effect(name, SR).process(np.zeros(N, np.float32))) == 3
    with pytest.raises(ValueError):
        make_effect("nope", SR)


def test_beat_flashes_on_kick_then_decays():
    e = make_effect("beat", SR)
    before = max(run(e, 80, 0.02, 40))
    kick = max(run(e, 80, 0.6, 1, start=40))
    later = max(run(e, 80, 0.02, 10, start=41))
    assert kick > before + 60
    assert later < kick - 60


def test_beat_does_not_flash_on_steady_sound():
    e = make_effect("beat", SR)
    run(e, 80, 0.3, 40)
    levels = [max(run(e, 80, 0.3, 1, start=40 + i)) for i in range(20)]
    assert max(levels) - min(levels) < 40


def test_beat_silence_is_black():
    e = make_effect("beat", SR)
    assert run(e, 80, 0.0, 10) == (0, 0, 0)


def test_mood_calm_is_warm_loud_is_hot_and_different():
    e = make_effect("mood", SR)
    run(e, 300, 0.5, 150)
    loud = run(e, 300, 0.5, 1, start=150)
    calm = run(e, 300, 0.02, 400, start=151)
    assert calm[0] >= calm[1] > calm[2]            # warm amber: r >= g > b
    assert loud[2] > loud[1]                         # hot magenta side: b > g
    assert calm != loud


def test_mood_silence_is_black_and_in_range():
    e = make_effect("mood", SR)
    assert run(e, 300, 0.0, 10) == (0, 0, 0)
    sq = np.where(np.arange(N) % 50 < 25, 1.0, -1.0).astype(np.float32)
    rgb = None
    for _ in range(20):
        rgb = e.process(sq)
    assert all(isinstance(c, int) and 0 <= c <= 255 for c in rgb)
