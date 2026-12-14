import sys

from leds.base import RGB, clamp_rgb


class ConsoleLed:
    """Terminal preview: a colored bar."""

    def set_color(self, rgb: RGB) -> None:
        r, g, b = clamp_rgb(rgb)
        sys.stdout.write(f"\r\x1b[48;2;{r};{g};{b}m{' ' * 40}\x1b[0m  ({r:3d},{g:3d},{b:3d})")
        sys.stdout.flush()

    def close(self) -> None:
        sys.stdout.write("\x1b[0m\n")
        sys.stdout.flush()
