import os

from leds.base import RGB, LedError, clamp_rgb

DEFAULT_PATH = "/sys/class/leds/asus::kbd_backlight"


class KeyboardLed:
    """ASUS laptop keyboard backlight via asus-wmi sysfs (single color zone)."""

    def __init__(self, path: str = DEFAULT_PATH):
        self._mode = os.path.join(path, "kbd_rgb_mode")
        self._brightness = os.path.join(path, "brightness")
        self._last: RGB | None = None
        if not os.access(self._mode, os.W_OK):
            raise LedError(
                f"Cannot write {self._mode} (missing or no permission). "
                "Try --output console."
            )
        self._write(self._brightness, "3")

    @staticmethod
    def _write(path: str, text: str) -> None:
        try:
            with open(path, "w") as f:
                f.write(text)
        except OSError as e:
            raise LedError(f"Failed writing {path}: {e}") from e

    def set_color(self, rgb: RGB) -> None:
        rgb = clamp_rgb(rgb)
        if rgb == self._last:
            return
        self._write(self._mode, "1 0 %d %d %d 0" % rgb)
        self._last = rgb

    def close(self) -> None:
        self._write(self._mode, "1 0 255 255 255 0")
        self._last = (255, 255, 255)
