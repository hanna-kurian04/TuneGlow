import queue

import numpy as np
import sounddevice as sd


class AudioError(Exception):
    pass


def frames(sample_rate: int = 44100, blocksize: int = 2048, device=None):
    """Yield mono float32 mic blocks. Drops old blocks if the consumer lags."""
    q: queue.Queue = queue.Queue(maxsize=4)

    def callback(indata, n, t, status):
        block = indata[:, 0].copy()
        try:
            q.put_nowait(block)
        except queue.Full:
            try:
                q.get_nowait()
            except queue.Empty:
                pass
            q.put_nowait(block)

    try:
        stream = sd.InputStream(samplerate=sample_rate, blocksize=blocksize, device=device,
                                channels=1, dtype="float32", callback=callback)
        stream.start()
    except Exception as e:
        raise AudioError(f"Cannot open microphone: {e}") from e
    try:
        while True:
            yield q.get()
    finally:
        stream.stop()
        stream.close()
