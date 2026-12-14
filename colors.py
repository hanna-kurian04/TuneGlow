import colorsys
import math

LOW_HZ = 100.0
HIGH_HZ = 4000.0
MAX_HUE = 0.75  # red (low pitch) -> violet (high pitch)


def hsv_to_rgb(h: float, s: float, v: float) -> tuple[int, int, int]:
    r, g, b = colorsys.hsv_to_rgb(h % 1.0, min(max(s, 0.0), 1.0), min(max(v, 0.0), 1.0))
    return int(round(r * 255)), int(round(g * 255)), int(round(b * 255))


def centroid_to_hue(centroid_hz: float) -> float:
    if centroid_hz <= LOW_HZ:
        return 0.0
    if centroid_hz >= HIGH_HZ:
        return MAX_HUE
    frac = math.log(centroid_hz / LOW_HZ) / math.log(HIGH_HZ / LOW_HZ)
    return frac * MAX_HUE
