import pytest
from leds.base import LedError
from leds.keyboard import KeyboardLed


@pytest.fixture
def fake(tmp_path):
    (tmp_path / "kbd_rgb_mode").write_text("")
    (tmp_path / "brightness").write_text("0")
    return tmp_path


def mode(p):
    return (p / "kbd_rgb_mode").read_text()


def test_keyboard_writes_format(fake):
    led = KeyboardLed(str(fake))
    led.set_color((10, 20, 30))
    assert mode(fake) == "1 0 10 20 30 0"
    assert (fake / "brightness").read_text() == "3"


def test_keyboard_clamps(fake):
    KeyboardLed(str(fake)).set_color((300, -5, 0))
    assert mode(fake) == "1 0 255 0 0 0"


def test_keyboard_close_restores_white(fake):
    led = KeyboardLed(str(fake))
    led.set_color((1, 2, 3))
    led.close()
    assert mode(fake) == "1 0 255 255 255 0"


def test_keyboard_missing_path_raises_LedError(tmp_path):
    with pytest.raises(LedError):
        KeyboardLed(str(tmp_path / "nope"))


def test_keyboard_skips_duplicate_writes(fake):
    led = KeyboardLed(str(fake))
    led.set_color((5, 5, 5))
    (fake / "kbd_rgb_mode").write_text("sentinel")
    led.set_color((5, 5, 5))
    assert mode(fake) == "sentinel"
