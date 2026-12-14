import argparse
import sys

from audio import AudioError, frames
from effects import EFFECTS, make_effect
from leds.base import LedError
from leds.console import ConsoleLed
from leds.keyboard import KeyboardLed

SAMPLE_RATE = 44100


def main(argv=None) -> int:
    ap = argparse.ArgumentParser(description="Tune Glow: LEDs follow the music heard by the mic")
    ap.add_argument("--output", choices=["keyboard", "console"], default="keyboard")
    ap.add_argument("--effect", choices=sorted(EFFECTS), default="bands",
                    help="bands: bass/mid/treble colors; beat: flash on bass hits; mood: calm amber -> intense magenta")
    ap.add_argument("--device", default=None, help="mic device index or name")
    args = ap.parse_args(argv)
    device = int(args.device) if args.device and args.device.isdigit() else args.device

    out = None
    try:
        out = KeyboardLed() if args.output == "keyboard" else ConsoleLed()
        effect = make_effect(args.effect, SAMPLE_RATE)
        for frame in frames(SAMPLE_RATE, device=device):
            out.set_color(effect.process(frame))
    except (LedError, AudioError) as e:
        print(f"error: {e}", file=sys.stderr)
        return 1
    except KeyboardInterrupt:
        pass
    finally:
        if out is not None:
            out.close()
    return 0


if __name__ == "__main__":
    sys.exit(main())
