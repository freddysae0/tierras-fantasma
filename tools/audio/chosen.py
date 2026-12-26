"""Which version of each sound is the one of the game, and how it is made.

picks.txt says it; what Freddy chooses in the page (choices.json) wins over it.
A sound of the catalogue with no letter is not in the game yet. "0" keeps the
sound that was there before the versions existed.
"""
import functools
import hashlib
import importlib
import json
import re
from pathlib import Path

import numpy as np

import catalog
import master
import measure
import synth

HERE = Path(__file__).resolve().parent
PICKS = HERE / "picks.txt"
CHOICES = HERE / "choices.json"
LETTERS = "0ABC"
WITH_VOICES = ("bestias", "monstruos", "voces")
# Every effect enters equally loud, and data/sounds.json decides the rest. The
# ceiling is for the dry ones, which are all peak.
LOUDNESS = -19.5
CEILING = 10 ** (-1.5 / 20)
# How many different takes: what is heard a thousand times needs more.
TAKES = {"step_": 5, "hoof_step": 4, "wolf_mount_step": 4, "swim": 3, "swing": 3, "hit_": 4, "hit_crit": 3, "hit_ghost": 3, "ui_type": 4, "ui_hover": 2,
         "parry": 3, "block": 3, "dodge": 2, "miss": 2, "arrow_": 3, "crossbow_shot": 2, "loot_item": 3, "money": 3, "splash": 2, "thunder": 3,
         "dot_": 3, "heal": 2, "heal_tick": 3, "gather_ore": 2, "gather_herb": 2, "body_fall": 2, "training_dummy": 3, "dance_step": 3,
         "clock_tick": 2, "gust": 2, "gull": 3, "owl": 2, "songbird": 4, "frog": 3, "cicada": 2, "wood_creak": 3, "stone_drip": 4, "whisper": 3,
         "npc_hello": 3, "npc_bye": 2}
SCHOOL_TAKES = {"_go": 2, "_hit": 3}
VOICE_TAKES = {"alert": 2, "attack": 3, "hurt": 3, "death": 1, "laugh": 2}


def read_picks():
    """What picks.txt says, without what is marked in the page."""
    found = {}
    for number, line in enumerate(PICKS.read_text(encoding="utf-8").splitlines(), 1):
        line = line.split("#")[0].strip()
        for word in line.split():
            name, _, letter = word.partition("=")
            if letter not in LETTERS or not letter or name in found:
                raise ValueError("picks.txt:%d: %s" % (number, word))
            # wolf_*=A: all the voices of a creature.
            for one in [e.id for e in entries().values() if e.family in WITH_VOICES and e.id.rpartition("_")[0] == name[:-2]] if name.endswith("_*") else [name]:
                found[one] = letter
    return found


@functools.lru_cache(None)
def letters():
    """id -> letter of every sound that is in the game."""
    found = read_picks()
    if CHOICES.exists():
        found.update({name: c["letter"] for name, c in json.loads(CHOICES.read_text(encoding="utf-8")).items() if c.get("letter")})
    return found


@functools.lru_cache(None)
def entries():
    return {e.id: e for e in catalog.read()}


def takes(entry):
    what = entry.id.rpartition("_")[2]
    if entry.family in WITH_VOICES and what in VOICE_TAKES:
        return VOICE_TAKES[what]
    if entry.family == "magia" and "_" + what in SCHOOL_TAKES and entry.exists:
        return SCHOOL_TAKES["_" + what]
    rules = [n for n in TAKES if entry.id == n or (n.endswith("_") or n == "swing") and entry.id.startswith(n)]
    return TAKES[max(rules, key=len)] if rules else 1


def names(entry):
    """What it is called in the game: the voices of the races are two, his and hers."""
    race, _, what = entry.id.rpartition("_")
    return ["%s_%s_%s" % (race, sex, what) for sex in "mf"] if entry.family == "voces" and what in catalog.PERSON else [entry.id]


@functools.lru_cache(None)
def in_game():
    """Name in the game -> entry, of all that is one of the new versions."""
    return {name: e for e in entries().values() if letters().get(e.id, "0") != "0" for name in names(e)}


def version(name):
    """The function that makes a sound of the game."""
    entry = in_game()[name]
    module = importlib.import_module("candidates." + entry.family)
    letter = letters()[entry.id]
    return module.VERSIONS[name][letter][1] if name == entry.id else module.APART[name][letter]


def _sources(module, seen):
    """A module of this folder and all those it is made with."""
    path = HERE / (module.replace(".", "/") + ".py")
    if module in seen or not path.exists():
        return seen
    seen[module] = path.read_bytes().replace(b"\r\n", b"\n")
    for a, b in re.findall(rb"^(?:from ([\w.]+) import|import ([\w.]+))", seen[module], re.M):
        _sources((a or b).decode(), seen)
    return seen


@functools.lru_cache(None)
def _hash_of(module):
    digest = hashlib.sha256()
    for _name, text in sorted(_sources(module, {}).items()):
        digest.update(text)
    return digest.hexdigest()


def source(entry):
    """Changes when the sound would: its code, its letter or how it is finished."""
    recipe = "%s %s %s %s" % (_hash_of("candidates." + entry.family), _hash_of("measure"), letters()[entry.id], (LOUDNESS, CEILING))
    return hashlib.sha256(recipe.encode()).hexdigest()[:16]


def make(name, take):
    """The samples (channels × samples) of an effect, ready to be written."""
    x = np.asarray(version(name)(synth.rng("%s %s %d" % (name, letters()[in_game()[name].id], take + 1))), float)
    x = x if x.ndim == 1 else x.mean(axis=0)  # the world puts it to the left or the right
    x = synth.filtered(x - x.mean(), 35, 14000, 1.0) * synth.envelope(len(x), 0.0008, min(0.02, len(x) / synth.SR / 4))
    # Vorbis can lose the last hundredths of a short file: let them be silence.
    x = np.concatenate([x, np.zeros(synth.samples(0.03))])[None, :]
    x = x * 10 ** ((LOUDNESS - measure.loudness(x)) / 20)
    return x * min(1.0, CEILING / np.abs(x).max())


def make_loop(name, level):
    """The samples of a background, as loud (dB) as the others of its kind."""
    x = np.atleast_2d(np.asarray(version(name)(synth.rng("%s %s 1" % (name, letters()[name]))), float))
    x = np.stack([synth.spectrum_filter(side, synth.band(28, 15000, 1.5)) for side in x])
    return master.soften(x * 10 ** ((level - measure.loudness(x)) / 20))
