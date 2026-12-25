"""Makes the versions of each sound (candidates/), measures them and serves the page to choose.

    py tools/audio/audition.py render --family armas [--only parry]
    py tools/audio/audition.py check  --family armas [--only parry]
    py tools/audio/audition.py look   --family armas --only parry   (picture of the spectrograms)
    py tools/audio/audition.py serve                                (page to listen and choose)

Everything goes to client/build/sonido/, which is not in the repository. What
is chosen is: tools/audio/choices.json. See docs/arte/audio.md.
"""
import argparse
import hashlib
import http.server
import importlib
import json
import os
import shutil
import sys
from concurrent.futures import ProcessPoolExecutor
from pathlib import Path

os.environ.setdefault("OMP_NUM_THREADS", "1")
import numpy as np

import catalog
import chosen
import master
import measure
import synth

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]
OUT = ROOT / "client" / "build" / "sonido"
CHOICES = HERE / "choices.json"
LETTERS = "ABC"
PORT = 8347
# The voice that each creature has now in the game (client/data/sounds.json).
VOICE_NOW = {"wolf": "canine", "dog": "canine", "fox": "canine", "bear": "giant", "boar": "boar", "deer": "hoofed", "goat": "hoofed", "hare": "small",
             "rat": "small", "bat": "small", "crow": "bird", "snake": "reptile", "spider": "insect", "crab": "insect", "horse": "hoofed",
             "highwayman": "human", "cultist": "human", "draugr": "undead", "wraith": "ghost", "wisp": "wisp", "kobold": "goblin", "imp": "goblin",
             "selkie": "aquatic", "pooka": "hoofed", "nuckelavee": "horror", "horror": "horror", "basilisk": "reptile", "lindworm": "dragon",
             "wyvern": "dragon", "giant": "giant", "kraken": "aquatic", "human": "human", "goblin": "goblin", "undead": "undead"}


def versions(family):
    """id -> {letter: (label, function)} of a family; empty if nobody has written it."""
    if not (HERE / "candidates" / (family + ".py")).exists():
        return {}
    return importlib.import_module("candidates." + family).VERSIONS


def now(entry):
    """What the game plays today for this sound: (kind, name) or None."""
    import ambiences
    import effects
    if entry.loop:
        kind = "ambience" if entry.id in ambiences.AMBIENCES else "place"
        return (kind, entry.id) if entry.exists else None
    who, _, what = entry.id.rpartition("_")
    name = "%s_%s" % (VOICE_NOW.get(who), what) if entry.family in ("bestias", "monstruos", "voces") and who in VOICE_NOW else entry.id
    return ("sfx", name) if name in effects.effects() else None


def finish(x, loop):
    """The same loudness for every version: otherwise the loudest always wins."""
    x = np.atleast_2d(np.asarray(x, float))
    if not np.isfinite(x).all() or np.abs(x).max() < 1e-9:
        raise ValueError("vacío o con números rotos")
    if loop:
        x = np.stack([synth.spectrum_filter(side, synth.band(28, 15000, 1.5)) for side in x])
    else:
        n = x.shape[1]
        x = np.stack([synth.filtered(side - side.mean(), 35, 14000, 1.0) * synth.envelope(n, 0.0008, min(0.02, n / synth.SR / 4)) for side in x])
        x = np.concatenate([x, np.zeros((len(x), synth.samples(0.03)))], axis=1)
    x = x * 10 ** ((-23.0 - measure.loudness(x)) / 20)
    return x * min(1.0, 0.89 / np.abs(x).max())


def sound(family, name, letter, take=1):
    entry = next(e for e in catalog.read() if e.id == name)
    if letter == "0":
        kind, current = now(entry)
        return finish(master.make(kind, current, 0), entry.loop)
    return finish(versions(family)[name][letter][1](synth.rng("%s %s %d" % (name, letter, take))), entry.loop)


def file_of(family, name, letter):
    return OUT / family / ("%s_%s.ogg" % (name, letter))


def _digest(family):
    digest = hashlib.sha256()
    names = ["synth", "effects", "ambiences", "audition"] + ["candidates/" + family, "candidates/kit"]
    for name in names:
        path = HERE / (name + ".py")
        if path.exists():
            digest.update(path.read_bytes())
    return digest.hexdigest()[:12]


def _render(job):
    family, name, letter = job
    try:
        x = sound(family, name, letter)
        path = file_of(family, name, letter)
        path.parent.mkdir(parents=True, exist_ok=True)
        master.write(path, x, "2" if x.shape[1] > 6 * synth.SR else "4", shutil.which("ffmpeg"))
        # Its shape, to draw it in the page.
        shape = [float(np.abs(part).max()) for part in np.array_split(x.mean(axis=0), 48)]
        top = max(shape) or 1.0
        return job, {"seconds": round(x.shape[1] / synth.SR, 2), "shape": [round(v / top, 2) for v in shape]}, ""
    except Exception as error:  # one broken sound must not stop the rest
        return job, None, "%s: %s" % (type(error).__name__, error)


def render(entries, jobs, force):
    OUT.mkdir(parents=True, exist_ok=True)
    (OUT / ".gdignore").touch()
    failed = 0
    for family in dict.fromkeys(e.family for e in entries):
        index = OUT / (family + ".json")
        known = json.loads(index.read_text(encoding="utf-8")) if index.exists() else {}
        made, digest = versions(family), _digest(family)
        todo = []
        for e in (e for e in entries if e.family == family):
            for letter in (["0"] if now(e) else []) + [v for v in LETTERS if v in made.get(e.id, {})]:
                key = "%s_%s" % (e.id, letter)
                if force or known.get(key, {}).get("digest") != digest or not file_of(family, e.id, letter).exists():
                    todo.append((family, e.id, letter))
        with ProcessPoolExecutor(jobs) as pool:
            for (_f, name, letter), info, error in pool.map(_render, todo):
                if error:
                    failed += 1
                    print("FALLA %s %s: %s" % (name, letter, error))
                    continue
                label = "La de ahora" if letter == "0" else made[name][letter][0]
                known["%s_%s" % (name, letter)] = dict(info, digest=digest, label=label)
        index.write_text(json.dumps(known, ensure_ascii=False), encoding="utf-8")
        print("%s: %d generados" % (family, len(todo) - failed))
    return failed


# --- listening with numbers -----------------------------------------------------

def _bands(x, frames=24, bands=28):
    """A small picture of a sound in dB: time × frequency, its loudest point at 0."""
    x = x.mean(axis=0)
    size = 1024
    starts = np.linspace(0, max(0, len(x) - size), frames).astype(int)
    x = np.concatenate([x, np.zeros(size)])
    power = np.abs(np.fft.rfft(np.stack([x[s:s + size] for s in starts]) * np.hanning(size), axis=1)) ** 2
    f = np.fft.rfftfreq(size, 1 / synth.SR)
    edges = np.geomspace(60, 14000, bands + 1)
    picture = np.stack([power[:, (f >= a) & (f < max(b, a + 45))].sum(axis=1) for a, b in zip(edges, edges[1:])], axis=1)
    return np.maximum(10 * np.log10(picture / (picture.max() + 1e-12) + 1e-9), -50)


def difference(x, y):
    """How different two sounds are: mean difference of their pictures, plus their lengths."""
    return float(np.abs(_bands(x) - _bands(y)).mean() + 6 * abs(np.log2(x.shape[1] / y.shape[1])))


def _check(job):
    entry, letters = job
    told, made = [], {}
    for letter in letters:
        try:
            x = made[letter] = sound(entry.family, entry.id, letter)
        except Exception as error:
            told.append("FALLA %s no suena: %s: %s" % (letter, type(error).__name__, error))
            continue
        mono = x.mean(axis=0)
        level = np.abs(mono)
        seconds = len(mono) / synth.SR - (0 if entry.loop else 0.03)
        f = np.fft.rfftfreq(len(mono), 1 / synth.SR)
        power = np.abs(np.fft.rfft(mono)) ** 2
        centre = (f * power).sum() / power.sum()
        begin = int(np.argmax(level > level.max() * 0.1)) / synth.SR
        crest = 20 * np.log10(level.max() / np.sqrt((mono ** 2).mean()))
        print("  %-22s %s %6.2f s  centro %5d Hz  empieza %3d ms  cresta %4.1f dB" % (entry.id, letter, seconds, centre, begin * 1000, crest))
        if not entry.seconds * 0.4 <= seconds <= entry.seconds * 2.2 and entry.family not in ("bestias", "monstruos", "voces"):
            told.append("aviso %s dura %.2f s y se esperaban unos %.2f" % (letter, seconds, entry.seconds))
        if not entry.loop and begin > max(0.06, entry.seconds * 0.35):
            told.append("aviso %s tarda %d ms en oírse" % (letter, begin * 1000))
        if centre > 7500:
            told.append("aviso %s es muy chillón (centro a %d Hz)" % (letter, centre))
        if not entry.loop and power[f > 150].sum() < 0.05 * power.sum():
            told.append("aviso %s es casi todo grave: en un portátil no se oirá" % letter)
        if entry.loop and (measure.join_jump(x) > 3 or abs(measure.join_level(x)) > 4):
            told.append("FALLA %s se nota el corte del bucle" % letter)
        if not entry.loop:
            other = sound(entry.family, entry.id, letter, take=2)
            if other.shape == x.shape and np.allclose(other, x):
                told.append("aviso %s no cambia de una toma a otra: usa r" % letter)
    pairs = [(a, b) for a in made for b in made if a < b]
    for a, b in pairs:
        d = difference(made[a], made[b])
        if d < 4.0:
            told.append("FALLA %s y %s se parecen demasiado (%.1f, mínimo 4)" % (a, b, d))
    return entry.id, told


def check(entries, jobs):
    bad = 0
    work = []
    for e in entries:
        letters = [v for v in LETTERS if v in versions(e.family).get(e.id, {})]
        if len(letters) < 3:
            print("FALLA %s: tiene %d versiones de 3" % (e.id, len(letters)))
            bad += 1
        if letters:
            work.append((e, letters))
    with ProcessPoolExecutor(jobs) as pool:
        for name, told in pool.map(_check, work):
            for line in told:
                bad += line.startswith("FALLA")
                print("%s · %s" % (name, line))
    print("%d sonidos, %d fallos" % (len(entries), bad))
    return bad


def look(entries):
    """One row per sound, one column per version: time to the right, high notes up."""
    from PIL import Image, ImageDraw
    entries = entries[:14]
    wide, high = 300, 130
    sheet = Image.new("RGB", (wide * 4, high * len(entries)), "black")
    draw = ImageDraw.Draw(sheet)
    for row, e in enumerate(entries):
        for column, letter in enumerate((["0"] if now(e) else []) + [v for v in LETTERS if v in versions(e.family).get(e.id, {})]):
            x = sound(e.family, e.id, letter)
            picture = ((_bands(x, 140, 40) + 50) / 50 * 255).astype(np.uint8).T[::-1]
            sheet.paste(Image.fromarray(picture).resize((wide - 8, high - 22)), (column * wide, row * high + 18))
            draw.text((column * wide + 2, row * high + 3), "%s %s %.2f s" % (e.id, letter, x.shape[1] / synth.SR), fill="yellow")
    path = OUT / ("espectros_%s.png" % entries[0].family)
    path.parent.mkdir(parents=True, exist_ok=True)
    sheet.save(path)
    print(path)


# --- the page -------------------------------------------------------------------

def data():
    import suno
    marked = json.loads(CHOICES.read_text(encoding="utf-8")) if CHOICES.exists() else {}
    picks = chosen.read_picks()
    families, files = [], {}
    for e in catalog.read():
        if e.family not in files:
            index = OUT / (e.family + ".json")
            files[e.family] = json.loads(index.read_text(encoding="utf-8")) if index.exists() else {}
            families.append({"id": e.family, "title": e.title, "sounds": []})
        options = [dict(letter=v, label=files[e.family][key]["label"], seconds=files[e.family][key]["seconds"], shape=files[e.family][key]["shape"],
                        file="%s/%s.ogg?%s" % (e.family, key, files[e.family][key]["digest"]))
                   for v in "0" + LETTERS if (key := "%s_%s" % (e.id, v)) in files[e.family]]
        families[-1]["sounds"].append({"id": e.id, "when": e.when, "character": e.character, "loop": e.loop, "options": options, "pick": picks.get(e.id, "")})
    return {"families": families, "music": suno.songs(), "choices": marked}


class Page(http.server.SimpleHTTPRequestHandler):
    def __init__(self, *args):
        super().__init__(*args, directory=str(OUT))

    def _answer(self, body, kind):
        self.send_response(200)
        self.send_header("Content-Type", kind)
        self.send_header("Content-Length", str(len(body)))
        self.send_header("Cache-Control", "no-store")
        self.end_headers()
        self.wfile.write(body)

    def do_GET(self):
        path = self.path.split("?")[0]
        if path == "/":
            self._answer((HERE / "audition.html").read_bytes(), "text/html; charset=utf-8")
        elif path == "/data":
            self._answer(json.dumps(data(), ensure_ascii=False).encode("utf-8"), "application/json")
        else:
            super().do_GET()

    def do_POST(self):
        # Only this page writes here, not another one open in the same browser.
        if self.path != "/choices" or self.headers.get("Origin") not in ("http://localhost:%d" % PORT, "http://127.0.0.1:%d" % PORT):
            self.send_error(403)
            return
        choices = json.loads(self.rfile.read(int(self.headers["Content-Length"])))
        CHOICES.write_text(json.dumps(choices, ensure_ascii=False, indent=1, sort_keys=True) + "\n", encoding="utf-8", newline="\n")
        self._answer(b"{}", "application/json")

    def log_message(self, *args):
        pass


def main():
    parser = argparse.ArgumentParser(description="Versiones de cada sonido para elegir.")
    parser.add_argument("what", choices=("render", "check", "look", "serve"))
    parser.add_argument("--family", default="")
    parser.add_argument("--only", default="", help="solo los sonidos cuyo nombre contiene este texto; varios, separados por comas")
    parser.add_argument("--jobs", type=int, default=1)
    parser.add_argument("--all", action="store_true", help="rehace también lo que no ha cambiado")
    options = parser.parse_args()
    entries = [e for e in catalog.read() if options.family in ("", e.family)]
    names = {e.id for e in entries}  # a whole name is only itself: wind is not wind_cold
    entries = [e for e in entries if any(t == e.id if t in names else t in e.id for t in options.only.split(","))]
    if options.what == "serve":
        print("http://localhost:%d" % PORT, flush=True)
        http.server.ThreadingHTTPServer(("127.0.0.1", PORT), Page).serve_forever()
    if not entries:
        parser.error("no hay ningún sonido con ese nombre")
    if options.what == "render":
        return 1 if render(entries, options.jobs, options.all) else 0
    if options.what == "check":
        return 1 if check(entries, options.jobs) else 0
    look(entries)
    return 0


if __name__ == "__main__":
    sys.exit(main())
