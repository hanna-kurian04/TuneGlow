from typing import Protocol

RGB = tuple[int, int, int]


class LedError(Exception):
    pass


class LedOutput(Protocol):
    def set_color(self, rgb: RGB) -> None: ...
    def close(self) -> None: ...


def clamp_rgb(rgb) -> RGB:
    r, g, b = (min(max(int(c), 0), 255) for c in rgb)
    return r, g, b
