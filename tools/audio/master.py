"""From the samples to the file: levels, ceiling and Ogg Vorbis."""
import subprocess
import wave

import numpy as np

import ambiences
import effects
import measure
import pieces
import score
import synth

# Loops: loudness of the whole. Effects: height of the highest peak.
AMBIENCE_LEVEL = -26.0
PLACE_LEVEL = -24.0
CEILING = 10 ** (-1.5 / 20)
QUALITY = {"music": "3", "ambience": "1", "place": "1", "sfx": "3"}


def soften(x):
    """The peaks that go over the ceiling bend instead of being cut."""
    knee = CEILING * 0.7
    loud = np.abs(x)
    over = loud > knee
    if over.any():
        room = CEILING - knee
        x = x.copy()
        x[over] = np.sign(x[over]) * (knee + room * np.tanh((loud[over] - knee) / room))
    return x


def make(kind, name, take):
    """The samples of a sound (channels × samples), ready to be written."""
    if kind == "music":
        piece = next(p for p in pieces.PIECES if p.name == name)
        x, level = score.render(piece), piece.level
    elif kind == "ambience":
        x, level = ambiences.AMBIENCES[name](), AMBIENCE_LEVEL
    elif kind == "place":
        x, level = ambiences.PLACES[name](), PLACE_LEVEL
    else:
        function, _takes, peak_db = effects.effects()[name]
        x = function(synth.rng("%s %d" % (name, take)))
        x = synth.filtered(x - x.mean(), 35, 14000, 1.0) * synth.envelope(len(x), 0.0008, min(0.02, len(x) / synth.SR / 4))
        # Vorbis can lose the last hundredths of a short file: let them be silence.
        x = np.concatenate([x * 10 ** (peak_db / 20) / np.abs(x).max(), np.zeros(synth.samples(0.03))])
        return x[None, :]
    x = synth.spectrum_filter(x[0], synth.band(28, 15000, 1.5))[None, :] if len(x) == 1 else \
        np.stack([synth.spectrum_filter(side, synth.band(28, 15000, 1.5)) for side in x])
    return soften(x * 10 ** ((level - measure.loudness(x)) / 20))


def write(path, x, quality, ffmpeg):
    data = (np.clip(x.T, -1, 1) * 32767).round().astype("<i2")
    if ffmpeg:
        command = [ffmpeg, "-v", "error", "-y", "-f", "s16le", "-ar", str(synth.SR), "-ac", str(x.shape[0]), "-i", "-",
                   "-c:a", "libvorbis", "-q:a", quality, "-fflags", "+bitexact", "-flags:a", "+bitexact", "-map_metadata", "-1", str(path)]
        subprocess.run(command, input=data.tobytes(), check=True)
        return
    half = x.mean(axis=0)
    half = synth.filtered(half, 1, 10000, 6)[::2] if len(half) % 2 == 0 else synth.filtered(half, 1, 10000, 6)[:-1:2]
    with wave.open(str(path), "wb") as out:
        out.setnchannels(1)
        out.setsampwidth(2)
        out.setframerate(synth.SR // 2)
        out.writeframes((np.clip(half, -1, 1) * 32767).round().astype("<i2").tobytes())
