"""Generates all the sound of the game in client/assets/audio/.

    py tools/audio/build.py               everything that has changed
    py tools/audio/build.py --only boss   only the sounds whose name has "boss" in it
    py tools/audio/build.py --check       fails if the files are not those of this code

Ogg Vorbis with ffmpeg; without it, mono WAV at 22 kHz (much bigger). Nothing
is ever downloaded or played. How it works and how to add a sound: docs/arte/audio.md.
"""
import argparse
import functools
import hashlib
import json
import os
import shutil
import sys
from concurrent.futures import ProcessPoolExecutor
from pathlib import Path

os.environ.setdefault("OMP_NUM_THREADS", "1")
import ambiences
import chosen
import effects
import master
import pieces

ROOT = Path(__file__).resolve().parents[2]
OUT = ROOT / "client" / "assets" / "audio"
MANIFEST = OUT / "manifest.json"
HERE = Path(__file__).resolve().parent
# The voices of the first batch: now each creature has its own.
RETIRED = tuple(v + "_" for v in ("canine", "hoofed", "small", "bird", "reptile", "dragon", "ghost", "insect", "aquatic"))
PLACE_SECONDS = 12  # the loops that sound at a point of the world are shorter


def catalog():
    """Everything there is to make: file name -> (kind, name, take)."""
    all_of = {}
    for piece in pieces.PIECES:
        all_of["music/" + piece.name] = ("music", piece.name, 0)
    for name in ambiences.AMBIENCES:
        all_of["ambience/" + name] = ("ambience", name, 0)
    for name in ambiences.PLACES:
        all_of["place/" + name] = ("place", name, 0)
    for entry in chosen.in_game(loop=True):
        kind = "place" if entry.seconds <= PLACE_SECONDS else "ambience"
        all_of["%s/%s" % (kind, entry.id)] = (kind, entry.id, 0)
    takes = {name: takes for name, (_function, takes, _peak) in effects.effects().items()
             if not name.startswith(RETIRED)}
    takes.update((e.id, chosen.takes(e)) for e in chosen.in_game(loop=False))
    for name in takes:
        for take in range(takes[name]):
            all_of["sfx/%s_%d" % (name, take + 1)] = ("sfx", name, take)
    return all_of


def version_of(name):
    """The entry of the catalogue if one of the new versions is in the game."""
    return chosen.entries()[name] if chosen.letters().get(name, "0") != "0" else None


# Which files of this folder each kind of sound is made with.
SOURCES = {"music": ("synth", "score", "pieces"), "ambience": ("synth", "ambiences"), "place": ("synth", "ambiences"),
           "sfx": ("synth", "ambiences", "effects")}


@functools.lru_cache(None)
def source_hash(kind, name):
    """Changes when the sound would. The new versions have their own."""
    if version_of(name):
        return chosen.source(version_of(name))
    digest = hashlib.sha256()
    for name in SOURCES[kind] + ("measure", "master"):
        digest.update((HERE / (name + ".py")).read_bytes().replace(b"\r\n", b"\n"))
    return digest.hexdigest()[:16]


def build_one(job):
    identifier, (kind, name, take), ffmpeg = job
    entry = version_of(name)
    if entry is None:
        x = master.make(kind, name, take)
    elif kind == "sfx":
        x = chosen.make(entry, take)
    else:
        x = chosen.make_loop(entry, master.PLACE_LEVEL if kind == "place" else master.AMBIENCE_LEVEL)
    file = identifier + (".ogg" if ffmpeg else ".wav")
    path = OUT / file
    path.parent.mkdir(parents=True, exist_ok=True)
    master.write(path, x, master.QUALITY[kind], ffmpeg)
    return identifier, {"file": file, "kind": kind, "seconds": round(x.shape[1] / master.synth.SR, 4), "source": source_hash(kind, name)}


def save(known):
    MANIFEST.write_text(json.dumps({"notes": "Generado por tools/audio/build.py. No lo edites a mano.",
                                    "sounds": dict(sorted(known.items()))}, ensure_ascii=False, indent=1) + "\n", encoding="utf-8", newline="\n")


def main():
    parser = argparse.ArgumentParser(description="Genera el sonido del juego.")
    parser.add_argument("--only", default="", help="solo los sonidos cuyo nombre contiene este texto")
    parser.add_argument("--check", action="store_true", help="solo comprueba que los archivos son los de este código")
    parser.add_argument("--all", action="store_true", help="rehace también lo que no ha cambiado")
    parser.add_argument("--jobs", type=int, default=int(os.environ.get("TF_BUILD_JOBS", "3")))
    options = parser.parse_args()
    known = json.loads(MANIFEST.read_text(encoding="utf-8"))["sounds"] if MANIFEST.exists() else {}
    wanted = catalog()
    old = [i for i, (kind, name, _take) in wanted.items()
           if i not in known or known[i]["source"] != source_hash(kind, name) or not (OUT / known[i]["file"]).exists()]
    gone = [i for i in known if i not in wanted]
    if options.check:
        for identifier in old + gone:
            print("desactualizado:", identifier)
        return 1 if old or gone else 0
    todo = [i for i in (wanted if options.all else old) if options.only in i]
    ffmpeg = shutil.which("ffmpeg")
    if not ffmpeg:
        print("No hay ffmpeg: salen WAV mono de 22 kHz, mucho más grandes.")
    done = 0
    with ProcessPoolExecutor(options.jobs) as pool:
        for identifier, entry in pool.map(build_one, [(i, wanted[i], ffmpeg) for i in todo], chunksize=4):
            known[identifier] = entry
            done += 1
            if done % 20 == 0:
                save(known)  # if the build is stopped, almost all that is done stays done
            print("%-28s %6.1f s" % (identifier, entry["seconds"]), flush=True)
    for identifier in gone:
        file = OUT / known.pop(identifier)["file"]
        for path in (file, file.with_name(file.name + ".import")):
            path.unlink(missing_ok=True)
    total = sum((OUT / s["file"]).stat().st_size for s in known.values())
    save(known)
    print("%d sonidos, %.1f MB" % (len(known), total / 1e6))
    return 0


if __name__ == "__main__":
    sys.exit(main())
