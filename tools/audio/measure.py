"""Listens with numbers: loudness, peaks and joins of the finished files."""
import subprocess

import numpy as np

import synth
from synth import SR


def _ear(f):
    """What the ear hears louder: less of the lowest, more of 2-5 kHz."""
    f = np.maximum(f, 1.0)
    return (1.0 / np.sqrt(1.0 + (90.0 / f) ** 4)) * (1.0 + 0.55 / (1.0 + (1700.0 / f) ** 2))


def loudness(x):
    """How loud a sound is, in dB: average of what the ear hears, without
    counting its silences (about what broadcasters call LUFS)."""
    heard = np.stack([synth.spectrum_filter(side, _ear) for side in x])
    size = int(0.4 * SR)
    power = (heard ** 2).mean(axis=0)
    blocks = np.array([power[i:i + size].mean() for i in range(0, max(1, len(power) - size + 1), size // 2)])
    blocks = blocks[blocks > 1e-9]
    if len(blocks) == 0:
        return -120.0
    kept = blocks[10 * np.log10(blocks) > 10 * np.log10(blocks.mean()) - 10]
    return 10 * np.log10(kept.mean())


def peak(x):
    return float(np.abs(x).max())


def join_jump(x):
    """How much the wave jumps from the last sample to the first, compared with
    the biggest jumps that it already makes (1 = as one of them)."""
    worst = 0.0
    for side in x:
        steps = np.abs(np.diff(side))
        # The jump, and what a straight line would have given.
        jump = abs(side[0] - side[-1])
        worst = max(worst, jump / (np.quantile(steps, 0.999) + 1e-9))
    return worst


def join_level(x, seconds=0.25):
    """Difference in dB between the end and the start: a cut would show here."""
    n = int(seconds * SR)
    level = lambda part: 10 * np.log10((part ** 2).mean() + 1e-12)
    return level(x[:, :n]) - level(x[:, -n:])


def decode(path, ffmpeg="ffmpeg"):
    """An audio file as channels × samples."""
    probe = subprocess.run([ffmpeg.replace("ffmpeg", "ffprobe"), "-v", "error", "-show_entries", "stream=channels", "-of", "csv=p=0", str(path)],
                           capture_output=True, check=True, text=True)
    channels = int(probe.stdout.strip().strip(","))
    raw = subprocess.run([ffmpeg, "-v", "error", "-i", str(path), "-f", "f32le", "-ar", str(SR), "-"], capture_output=True, check=True).stdout
    return np.frombuffer(raw, "<f4").reshape(-1, channels).T.astype(float)
